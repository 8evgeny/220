/*
 * ARM64 libOpenCL.so.1 shim for the OpenCL -> host-GPU bridge.
 *
 * Every exported entry point is a thin RPC stub: it serialises the call into
 * protocol.h's compact binary format, sends it over a Unix socket to the
 * x86-64 host server, and blocks until the reply arrives.  Real OpenCL
 * objects live only in the host process; the ARM side sees uint64 tokens in
 * the pointer-sized opaque cl_* handle types.
 *
 * Symbol versions OPENCL_1.0 / OPENCL_1.2 are supplied by cl_arm_shim.map.
 * They are mandatory: lib_trac_tmml_8_CL.so imports e.g. clGetPlatformIDs@
 * OPENCL_1.0 and clRetainDevice@OPENCL_1.2; an unversioned definition does
 * NOT satisfy those relocations.
 *
 * Execution model: NDRange kernels are executed *synchronously* on the host
 * (clEnqueueNDRangeKernel followed by clFinish) before the reply is sent.
 * Writes/reads are likewise forced blocking.  With the tracker's single
 * in-order command queue this is semantically equivalent and avoids having
 * to model cl_event lifetime across the RPC boundary.
 *
 * Only the 23 symbols needed by lib_trac_tmml_8_CL.so are exported.  Any
 * other OpenCL entry point is deliberately absent (it will produce a load
 * error rather than silently running on the CPU).
 */
#define _GNU_SOURCE
#include "../protocol.h"

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <stddef.h>

/* ---- minimal Khronos types (architecture-neutral, from CL/cl.h) -------- */
typedef int32_t   cl_int;
typedef uint32_t  cl_uint;
typedef uint64_t  cl_ulong;
typedef cl_ulong  cl_bitfield;
typedef cl_bitfield cl_device_type;
typedef cl_bitfield cl_mem_flags;
typedef cl_bitfield cl_command_queue_properties;
typedef intptr_t  cl_context_properties;
typedef cl_uint   cl_bool;
typedef cl_uint   cl_platform_info;
typedef cl_uint   cl_device_info;
typedef cl_uint   cl_program_build_info;

typedef struct _cl_platform_id    *cl_platform_id;
typedef struct _cl_device_id      *cl_device_id;
typedef struct _cl_context        *cl_context;
typedef struct _cl_program        *cl_program;
typedef struct _cl_kernel         *cl_kernel;
typedef struct _cl_mem            *cl_mem;
typedef struct _cl_command_queue  *cl_command_queue;
typedef struct _cl_event          *cl_event;

#define CL_CALLBACK
#define CL_SUCCESS 0

#define EXPORT __attribute__((visibility("default")))

/* ---- RPC plumbing ------------------------------------------------------ */
typedef struct {
    oclb_buf req;
    oclb_buf rep;
    oclb_cur cur;
    int      st;
} rpc_ctx;

static int g_fd = -1;
static uint32_t g_seq;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static void rpc_init(rpc_ctx *c)
{
    memset(c, 0, sizeof(*c));
    c->st = OCLB_ERR_TRANSPORT;
}

static void rpc_fini(rpc_ctx *c)
{
    oclb_b_free(&c->req);
    oclb_b_free(&c->rep);
}

static int connect_bridge(void)
{
    /* Server restart between calls must not kill the guest process. */
    signal(SIGPIPE, SIG_IGN);
    const char *force_path = getenv("OCLB_FORCE_PATH");
    struct sockaddr_un sa;
    int fd;

    if (!force_path || !*force_path || force_path[0] == '0') {
        memset(&sa, 0, sizeof(sa));
        sa.sun_family = AF_UNIX;
        /* abstract namespace: sun_path[0] must stay NUL */
        size_t nl = strlen(OCLB_ABSTRACT_NAME);
        if (nl + 1 < sizeof(sa.sun_path)) {
            memcpy(sa.sun_path + 1, OCLB_ABSTRACT_NAME, nl);
            socklen_t alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path)
                                         + 1 + nl);
            fd = socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd >= 0) {
                if (connect(fd, (struct sockaddr *)&sa, alen) == 0)
                    return fd;
                close(fd);
            }
        }
    }

    memset(&sa, 0, sizeof(sa));
    sa.sun_family = AF_UNIX;
    strncpy(sa.sun_path, OCLB_FS_PATH, sizeof(sa.sun_path) - 1);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    if (connect(fd, (struct sockaddr *)&sa, (socklen_t)sizeof(sa)) == 0)
        return fd;
    close(fd);
    return -1;
}

/* Returns 0 on a complete request/reply exchange.  c->st then holds the
 * cl_int status from the server; c->cur is positioned at the reply payload.
 * On transport failure c->st = OCLB_ERR_TRANSPORT and the cached fd is
 * dropped so the next call reconnects. */
static int rpc_do(rpc_ctx *c, uint32_t op)
{
    uint32_t seq = 0, rseq = 0, kind = 0;
    int ok = 0;

    pthread_mutex_lock(&g_lock);
    if (g_fd < 0)
        g_fd = connect_bridge();
    if (g_fd >= 0) {
        seq = ++g_seq;
        if (oclb_send_frame(g_fd, op, seq, &c->req) == 0 &&
            oclb_recv_frame(g_fd, &kind, &rseq, &c->rep) == 0 &&
            rseq == seq) {
            c->st = (int)(int32_t)kind;
            oclb_c_init(&c->cur, c->rep.buf, c->rep.len);
            ok = 1;
        }
    }
    if (!ok) {
        if (g_fd >= 0)
            close(g_fd);
        g_fd = -1;
        c->st = OCLB_ERR_TRANSPORT;
    }
    pthread_mutex_unlock(&g_lock);
    return ok ? 0 : -1;   /* 0 == success, matching all call sites */
}

static uint64_t h2t(void *h) { return (uint64_t)(uintptr_t)h; }
static void *t2h(uint64_t t) { return (void *)(uintptr_t)t; }

/* Generic info query: u64 handle, u32 param_name, u64 size, u32 have_value
 * -> u64 size_ret, blob data. */
static cl_int do_info(uint32_t op, uint64_t handle, uint32_t param_name,
                      size_t size, void *value, size_t *size_ret)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u64(&c.req, handle);
    oclb_b_u32(&c.req, param_name);
    oclb_b_u64(&c.req, (uint64_t)size);
    oclb_b_u32(&c.req, value ? 1 : 0);

    if (rpc_do(&c, op) == 0) {
        uint64_t ret = oclb_g_u64(&c.cur);
        uint64_t n = 0;
        const uint8_t *data = oclb_g_blob(&c.cur, &n);
        if (!c.cur.err) {
            if (value && size && data && n)
                memcpy(value, data, (size_t)(n < size ? n : size));
            if (size_ret)
                *size_ret = (size_t)ret;
            st = (cl_int)c.st;
        } else {
            st = OCLB_ERR_TRANSPORT;
        }
    } else {
        st = (cl_int)c.st;
    }
    rpc_fini(&c);
    return st;
}

/* ---------------------------------------------------------------------- */
EXPORT cl_int clGetPlatformIDs(cl_uint num_entries, cl_platform_id *platforms,
                               cl_uint *num_platforms)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u32(&c.req, num_entries);
    oclb_b_u32(&c.req, platforms ? 1 : 0);
    oclb_b_u32(&c.req, num_platforms ? 1 : 0);

    if (rpc_do(&c, OCLB_OP_GET_PLATFORM_IDS) == 0) {
        uint32_t count = oclb_g_u32(&c.cur);
        uint32_t ntok = oclb_g_u32(&c.cur);
        if (!c.cur.err) {
            for (uint32_t i = 0; i < ntok; ++i) {
                uint64_t tok = oclb_g_u64(&c.cur);
                if (platforms && i < count && i < num_entries)
                    platforms[i] = (cl_platform_id)t2h(tok);
            }
            if (!c.cur.err) {
                if (num_platforms)
                    *num_platforms = count;
                st = (cl_int)c.st;
            } else {
                st = OCLB_ERR_TRANSPORT;
            }
        } else {
            st = OCLB_ERR_TRANSPORT;
        }
    } else {
        st = (cl_int)c.st;
    }
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clGetPlatformInfo(cl_platform_id platform,
                                cl_platform_info param_name,
                                size_t param_value_size, void *param_value,
                                size_t *param_value_size_ret)
{
    return do_info(OCLB_OP_GET_PLATFORM_INFO, h2t(platform), param_name,
                   param_value_size, param_value, param_value_size_ret);
}

EXPORT cl_int clGetDeviceIDs(cl_platform_id platform, cl_device_type device_type,
                             cl_uint num_entries, cl_device_id *devices,
                             cl_uint *num_devices)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(platform));
    oclb_b_u64(&c.req, (uint64_t)device_type);
    oclb_b_u32(&c.req, num_entries);
    oclb_b_u32(&c.req, devices ? 1 : 0);
    oclb_b_u32(&c.req, num_devices ? 1 : 0);

    if (rpc_do(&c, OCLB_OP_GET_DEVICE_IDS) == 0) {
        uint32_t count = oclb_g_u32(&c.cur);
        uint32_t ntok = oclb_g_u32(&c.cur);
        if (!c.cur.err) {
            for (uint32_t i = 0; i < ntok; ++i) {
                uint64_t tok = oclb_g_u64(&c.cur);
                if (devices && i < count && i < num_entries)
                    devices[i] = (cl_device_id)t2h(tok);
            }
            if (!c.cur.err) {
                if (num_devices)
                    *num_devices = count;
                st = (cl_int)c.st;
            } else {
                st = OCLB_ERR_TRANSPORT;
            }
        } else {
            st = OCLB_ERR_TRANSPORT;
        }
    } else {
        st = (cl_int)c.st;
    }
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clGetDeviceInfo(cl_device_id device, cl_device_info param_name,
                              size_t param_value_size, void *param_value,
                              size_t *param_value_size_ret)
{
    return do_info(OCLB_OP_GET_DEVICE_INFO, h2t(device), param_name,
                   param_value_size, param_value, param_value_size_ret);
}

EXPORT cl_context clCreateContext(const cl_context_properties *properties,
                                  cl_uint num_devices,
                                  const cl_device_id *devices,
                                  void (CL_CALLBACK *pfn_notify)(const char *,
                                          const void *, size_t, void *),
                                  void *user_data, cl_int *errcode_ret)
{
    rpc_ctx c;
    uint64_t tok = 0;
    cl_int st = OCLB_ERR_TRANSPORT;
    (void)pfn_notify;
    (void)user_data;
    rpc_init(&c);

    /* Send the whole properties array including its terminating zero; the
     * host rewrites CL_CONTEXT_PLATFORM's value from token to real object. */
    uint32_t nprops = 0;
    if (properties) {
        while (properties[nprops] != 0)
            ++nprops;
        ++nprops; /* terminating 0 */
    }
    oclb_b_u32(&c.req, nprops);
    for (uint32_t i = 0; i < nprops; ++i)
        oclb_b_u64(&c.req, (uint64_t)(uintptr_t)properties[i]);
    oclb_b_u32(&c.req, num_devices);
    for (uint32_t i = 0; i < num_devices; ++i)
        oclb_b_u64(&c.req, h2t(devices ? devices[i] : NULL));
    oclb_b_u32(&c.req, pfn_notify ? 1 : 0);

    if (rpc_do(&c, OCLB_OP_CREATE_CONTEXT) == 0) {
        tok = oclb_g_u64(&c.cur);
        int32_t err = (int32_t)oclb_g_u32(&c.cur);
        if (!c.cur.err) {
            st = (cl_int)err;
        }
    } else {
        st = (cl_int)c.st;
    }
    if (errcode_ret)
        *errcode_ret = st;
    rpc_fini(&c);
    return st == CL_SUCCESS ? (cl_context)t2h(tok) : NULL;
}

EXPORT cl_mem clCreateBuffer(cl_context context, cl_mem_flags flags, size_t size,
                             void *host_ptr, cl_int *errcode_ret)
{
    rpc_ctx c;
    uint64_t tok = 0;
    cl_int st = OCLB_ERR_TRANSPORT;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(context));
    oclb_b_u64(&c.req, (uint64_t)flags);
    oclb_b_u64(&c.req, (uint64_t)size);
    oclb_b_u32(&c.req, host_ptr ? 1 : 0);
    if (host_ptr && size)
        oclb_b_blob(&c.req, host_ptr, (uint64_t)size);
    else
        oclb_b_u64(&c.req, 0);

    if (rpc_do(&c, OCLB_OP_CREATE_BUFFER) == 0) {
        tok = oclb_g_u64(&c.cur);
        int32_t err = (int32_t)oclb_g_u32(&c.cur);
        if (!c.cur.err)
            st = (cl_int)err;
    } else {
        st = (cl_int)c.st;
    }
    if (errcode_ret)
        *errcode_ret = st;
    rpc_fini(&c);
    return st == CL_SUCCESS ? (cl_mem)t2h(tok) : NULL;
}

EXPORT cl_program clCreateProgramWithSource(cl_context context, cl_uint count,
                                            const char **strings,
                                            const size_t *lengths,
                                            cl_int *errcode_ret)
{
    rpc_ctx c;
    uint64_t tok = 0;
    cl_int st = OCLB_ERR_TRANSPORT;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(context));
    oclb_b_u32(&c.req, count);
    for (cl_uint i = 0; i < count; ++i) {
        uint64_t len = lengths ? (uint64_t)lengths[i] : (uint64_t)strlen(strings[i]);
        oclb_b_blob(&c.req, strings[i], len);
    }

    if (rpc_do(&c, OCLB_OP_CREATE_PROGRAM_WITH_SOURCE) == 0) {
        tok = oclb_g_u64(&c.cur);
        int32_t err = (int32_t)oclb_g_u32(&c.cur);
        if (!c.cur.err)
            st = (cl_int)err;
    } else {
        st = (cl_int)c.st;
    }
    if (errcode_ret)
        *errcode_ret = st;
    rpc_fini(&c);
    return st == CL_SUCCESS ? (cl_program)t2h(tok) : NULL;
}

EXPORT cl_int clBuildProgram(cl_program program, cl_uint num_devices,
                             const cl_device_id *device_list,
                             const char *options,
                             void (CL_CALLBACK *pfn_notify)(cl_program, void *),
                             void *user_data)
{
    rpc_ctx c;
    cl_int st;
    (void)pfn_notify;
    (void)user_data;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(program));
    oclb_b_u32(&c.req, num_devices);
    for (cl_uint i = 0; i < num_devices; ++i)
        oclb_b_u64(&c.req, h2t(device_list ? device_list[i] : NULL));
    oclb_b_str(&c.req, options ? options : "");

    (void)rpc_do(&c, OCLB_OP_BUILD_PROGRAM);
    st = (cl_int)c.st;
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clGetProgramBuildInfo(cl_program program, cl_device_id device,
                                    cl_program_build_info param_name,
                                    size_t param_value_size, void *param_value,
                                    size_t *param_value_size_ret)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(program));
    oclb_b_u64(&c.req, h2t(device));
    oclb_b_u32(&c.req, param_name);
    oclb_b_u64(&c.req, (uint64_t)param_value_size);
    oclb_b_u32(&c.req, param_value ? 1 : 0);

    if (rpc_do(&c, OCLB_OP_GET_PROGRAM_BUILD_INFO) == 0) {
        uint64_t ret = oclb_g_u64(&c.cur);
        uint64_t n = 0;
        const uint8_t *data = oclb_g_blob(&c.cur, &n);
        if (!c.cur.err) {
            if (param_value && param_value_size && data && n)
                memcpy(param_value, data,
                       (size_t)(n < param_value_size ? n : param_value_size));
            if (param_value_size_ret)
                *param_value_size_ret = (size_t)ret;
            st = (cl_int)c.st;
        } else {
            st = OCLB_ERR_TRANSPORT;
        }
    } else {
        st = (cl_int)c.st;
    }
    rpc_fini(&c);
    return st;
}

EXPORT cl_kernel clCreateKernel(cl_program program, const char *kernel_name,
                                cl_int *errcode_ret)
{
    rpc_ctx c;
    uint64_t tok = 0;
    cl_int st = OCLB_ERR_TRANSPORT;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(program));
    oclb_b_str(&c.req, kernel_name ? kernel_name : "");

    if (rpc_do(&c, OCLB_OP_CREATE_KERNEL) == 0) {
        tok = oclb_g_u64(&c.cur);
        int32_t err = (int32_t)oclb_g_u32(&c.cur);
        if (!c.cur.err)
            st = (cl_int)err;
    } else {
        st = (cl_int)c.st;
    }
    if (errcode_ret)
        *errcode_ret = st;
    rpc_fini(&c);
    return st == CL_SUCCESS ? (cl_kernel)t2h(tok) : NULL;
}

EXPORT cl_int clSetKernelArg(cl_kernel kernel, cl_uint arg_index, size_t arg_size,
                             const void *arg_value)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(kernel));
    oclb_b_u32(&c.req, arg_index);
    oclb_b_u64(&c.req, (uint64_t)arg_size);
    oclb_b_u32(&c.req, arg_value ? 1 : 0);
    if (arg_value && arg_size)
        oclb_b_blob(&c.req, arg_value, (uint64_t)arg_size);
    else
        oclb_b_u64(&c.req, 0);

    (void)rpc_do(&c, OCLB_OP_SET_KERNEL_ARG);
    st = (cl_int)c.st;
    rpc_fini(&c);
    return st;
}

EXPORT cl_command_queue clCreateCommandQueue(cl_context context,
                                             cl_device_id device,
                                             cl_command_queue_properties properties,
                                             cl_int *errcode_ret)
{
    rpc_ctx c;
    uint64_t tok = 0;
    cl_int st = OCLB_ERR_TRANSPORT;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(context));
    oclb_b_u64(&c.req, h2t(device));
    oclb_b_u64(&c.req, (uint64_t)properties);

    if (rpc_do(&c, OCLB_OP_CREATE_COMMAND_QUEUE) == 0) {
        tok = oclb_g_u64(&c.cur);
        int32_t err = (int32_t)oclb_g_u32(&c.cur);
        if (!c.cur.err)
            st = (cl_int)err;
    } else {
        st = (cl_int)c.st;
    }
    if (errcode_ret)
        *errcode_ret = st;
    rpc_fini(&c);
    return st == CL_SUCCESS ? (cl_command_queue)t2h(tok) : NULL;
}

EXPORT cl_int clEnqueueWriteBuffer(cl_command_queue command_queue, cl_mem buffer,
                                   cl_bool blocking_write, size_t offset,
                                   size_t cb, const void *ptr,
                                   cl_uint num_events_in_wait_list,
                                   const cl_event *event_wait_list,
                                   cl_event *event)
{
    rpc_ctx c;
    cl_int st;
    (void)event_wait_list;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(command_queue));
    oclb_b_u64(&c.req, h2t(buffer));
    oclb_b_u32(&c.req, blocking_write ? 1 : 0);
    oclb_b_u64(&c.req, (uint64_t)offset);
    oclb_b_u64(&c.req, (uint64_t)cb);
    oclb_b_u32(&c.req, num_events_in_wait_list);
    oclb_b_u32(&c.req, event ? 1 : 0);
    if (ptr && cb)
        oclb_b_blob(&c.req, ptr, (uint64_t)cb);
    else
        oclb_b_u64(&c.req, 0);

    (void)rpc_do(&c, OCLB_OP_ENQUEUE_WRITE_BUFFER);
    st = (cl_int)c.st;
    if (event)
        *event = NULL;
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clEnqueueReadBuffer(cl_command_queue command_queue, cl_mem buffer,
                                  cl_bool blocking_read, size_t offset,
                                  size_t cb, void *ptr,
                                  cl_uint num_events_in_wait_list,
                                  const cl_event *event_wait_list,
                                  cl_event *event)
{
    rpc_ctx c;
    cl_int st;
    (void)event_wait_list;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(command_queue));
    oclb_b_u64(&c.req, h2t(buffer));
    oclb_b_u32(&c.req, blocking_read ? 1 : 0);
    oclb_b_u64(&c.req, (uint64_t)offset);
    oclb_b_u64(&c.req, (uint64_t)cb);
    oclb_b_u32(&c.req, num_events_in_wait_list);
    oclb_b_u32(&c.req, event ? 1 : 0);

    if (rpc_do(&c, OCLB_OP_ENQUEUE_READ_BUFFER) == 0) {
        uint64_t n = 0;
        const uint8_t *data = oclb_g_blob(&c.cur, &n);
        if (!c.cur.err) {
            if (ptr && cb && data)
                memcpy(ptr, data, (size_t)(n < cb ? n : cb));
            st = (cl_int)c.st;
        } else {
            st = OCLB_ERR_TRANSPORT;
        }
    } else {
        st = (cl_int)c.st;
    }
    if (event)
        *event = NULL;
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clEnqueueNDRangeKernel(cl_command_queue command_queue,
                                     cl_kernel kernel, cl_uint work_dim,
                                     const size_t *global_work_offset,
                                     const size_t *global_work_size,
                                     const size_t *local_work_size,
                                     cl_uint num_events_in_wait_list,
                                     const cl_event *event_wait_list,
                                     cl_event *event)
{
    rpc_ctx c;
    cl_int st;
    (void)event_wait_list;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(command_queue));
    oclb_b_u64(&c.req, h2t(kernel));
    oclb_b_u32(&c.req, work_dim);
    oclb_b_u32(&c.req, global_work_offset ? 1 : 0);
    for (int i = 0; i < 3; ++i)
        oclb_b_u64(&c.req, global_work_offset ? (uint64_t)global_work_offset[i] : 0);
    for (int i = 0; i < 3; ++i)
        oclb_b_u64(&c.req, global_work_size ? (uint64_t)global_work_size[i] : 0);
    oclb_b_u32(&c.req, local_work_size ? 1 : 0);
    for (int i = 0; i < 3; ++i)
        oclb_b_u64(&c.req, local_work_size ? (uint64_t)local_work_size[i] : 0);
    oclb_b_u32(&c.req, num_events_in_wait_list);
    oclb_b_u32(&c.req, event ? 1 : 0);

    (void)rpc_do(&c, OCLB_OP_ENQUEUE_NDRANGE_KERNEL);
    st = (cl_int)c.st;
    if (event)
        *event = NULL;
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clFinish(cl_command_queue command_queue)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(command_queue));
    (void)rpc_do(&c, OCLB_OP_FINISH);
    st = (cl_int)c.st;
    rpc_fini(&c);
    return st;
}

/* ---- release / retain --------------------------------------------------- */
static cl_int release_one(uint32_t op, void *obj)
{
    rpc_ctx c;
    cl_int st;
    rpc_init(&c);
    oclb_b_u64(&c.req, h2t(obj));
    (void)rpc_do(&c, op);
    st = (cl_int)c.st;
    rpc_fini(&c);
    return st;
}

EXPORT cl_int clReleaseContext(cl_context context)
{ return release_one(OCLB_OP_RELEASE_CONTEXT, context); }

EXPORT cl_int clReleaseProgram(cl_program program)
{ return release_one(OCLB_OP_RELEASE_PROGRAM, program); }

EXPORT cl_int clReleaseKernel(cl_kernel kernel)
{ return release_one(OCLB_OP_RELEASE_KERNEL, kernel); }

EXPORT cl_int clReleaseMemObject(cl_mem memobj)
{ return release_one(OCLB_OP_RELEASE_MEM_OBJECT, memobj); }

EXPORT cl_int clReleaseCommandQueue(cl_command_queue command_queue)
{ return release_one(OCLB_OP_RELEASE_COMMAND_QUEUE, command_queue); }

EXPORT cl_int clReleaseDevice(cl_device_id device)
{ return release_one(OCLB_OP_RELEASE_DEVICE, device); }

EXPORT cl_int clRetainDevice(cl_device_id device)
{ return release_one(OCLB_OP_RETAIN_DEVICE, device); }
