/*
 * Host-side RPC server for the ARM64 OpenCL shim.
 *
 * Runs on x86-64 against the host's real OpenCL ICD loader.  At startup it
 * enumerates every platform, picks the one whose CL_PLATFORM_NAME contains
 * "NVIDIA CUDA" (so Intel OpenCL is never selected), logs the platform and
 * GPU device, and serves requests from qemu-user.
 *
 * Nothing from the tracker runs here: the ARM .so stays under qemu.  Only
 * OpenCL API calls are forwarded.  Tokens handed to the ARM side are opaque
 * uint64 values; the mapping table below is private to this process.
 *
 * Performance modes (OCLB_PERF_MODE, default full):
 *   full = native RTX 5070 timing, zero synthetic slowdown (byte-identical to
 *          the original behaviour; used by all functional tests).
 *   mali = add synthetic latency after every NDRange so the guest observes
 *          Mali-G610-like kernel timings; see gpu_profile.json.
 * Neither mode changes buffer bytes or kernel results.
 */
#define _GNU_SOURCE
#include <CL/cl.h>

#include "gpu_server.h"
#include "../protocol.h"

#include <signal.h>
#include <stdio.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>

#define MAX_TOKENS 4096
#define MAX_PLATFORMS 16
#define MAX_DEVICES 64

typedef enum {
    TK_PLATFORM, TK_DEVICE, TK_CONTEXT, TK_PROGRAM,
    TK_KERNEL, TK_MEM, TK_QUEUE, TK_EVENT
} tok_type;

typedef struct {
    uint64_t id;
    int      used;
    tok_type type;
    void    *obj;       /* real cl_* object (all are pointers) */
    int      dev_refs;  /* synthetic refcount for device tokens */
} token_entry;

static token_entry g_tokens[MAX_TOKENS];
static uint64_t g_next_id = OCLB_TOKEN_PREFIX;
static cl_platform_id g_platform;
static uint64_t g_platform_token;
static cl_device_id g_devices[MAX_DEVICES];
static uint64_t g_device_tokens[MAX_DEVICES];
static cl_uint g_ndevices;
static int g_verbose;
static int g_path_fd = -1;
static int g_abstract_fd = -1;
static oclb_perf_cfg g_perf;

static const char *tok_name(tok_type t)
{
    switch (t) {
    case TK_PLATFORM: return "platform";
    case TK_DEVICE:   return "device";
    case TK_CONTEXT:  return "context";
    case TK_PROGRAM:  return "program";
    case TK_KERNEL:   return "kernel";
    case TK_MEM:      return "mem";
    case TK_QUEUE:    return "queue";
    case TK_EVENT:    return "event";
    }
    return "?";
}

static uint64_t token_new(tok_type type, void *obj)
{
    if (!obj)
        return 0;
    /* Reuse an existing token for the same object (e.g. repeated device
     * enumeration) instead of leaking slots on every query. */
    for (int i = 0; i < MAX_TOKENS; ++i)
        if (g_tokens[i].used && g_tokens[i].type == type && g_tokens[i].obj == obj)
            return g_tokens[i].id;
    for (int i = 0; i < MAX_TOKENS; ++i) {
        token_entry *e = &g_tokens[i];
        if (!e->used) {
            e->used = 1;
            e->type = type;
            e->obj = obj;
            e->dev_refs = (type == TK_DEVICE) ? 1 : 0;
            e->id = g_next_id++;
            return e->id;
        }
    }
    fprintf(stderr, "[bridge] token table full\n");
    return 0;
}

static token_entry *token_find_id(uint64_t id)
{
    if (!id)
        return NULL;
    for (int i = 0; i < MAX_TOKENS; ++i)
        if (g_tokens[i].used && g_tokens[i].id == id)
            return &g_tokens[i];
    return NULL;
}

static void *token_get(uint64_t id, tok_type type)
{
    token_entry *e = token_find_id(id);
    if (!e) {
        fprintf(stderr, "[bridge] bad token 0x%llx (expected %s)\n",
                (unsigned long long)id, tok_name(type));
        return NULL;
    }
    if (e->type != type) {
        fprintf(stderr, "[bridge] token type mismatch: 0x%llx is %s, expected %s\n",
                (unsigned long long)id, tok_name(e->type), tok_name(type));
        return NULL;
    }
    return e->obj;
}

static void token_drop(uint64_t id)
{
    token_entry *e = token_find_id(id);
    if (e) {
        e->used = 0;
        e->obj = NULL;
        e->id = 0;
    }
}

/* ---- platform / device selection --------------------------------------- */
static void die(const char *msg)
{
    fprintf(stderr, "[bridge] FATAL: %s\n", msg);
    exit(2);
}

static void select_nvidia(void)
{
    cl_int err;
    cl_uint nplat = 0;
    cl_platform_id plats[MAX_PLATFORMS];

    err = clGetPlatformIDs(MAX_PLATFORMS, plats, &nplat);
    if (err != CL_SUCCESS || nplat == 0)
        die("clGetPlatformIDs failed / no OpenCL platforms");

    for (cl_uint i = 0; i < nplat; ++i) {
        char name[256] = {0};
        size_t got = 0;
        clGetPlatformInfo(plats[i], CL_PLATFORM_NAME, sizeof(name) - 1,
                          name, &got);
        name[sizeof(name) - 1] = '\0';
        fprintf(stderr, "[bridge] platform[%u]: %s\n", i, name);
        if (strstr(name, "NVIDIA CUDA"))
            g_platform = plats[i];
    }
    if (!g_platform)
        die("no platform with \"NVIDIA CUDA\" in CL_PLATFORM_NAME");

    char pname[256] = {0}, pver[256] = {0};
    clGetPlatformInfo(g_platform, CL_PLATFORM_NAME, sizeof(pname) - 1, pname, NULL);
    clGetPlatformInfo(g_platform, CL_PLATFORM_VERSION, sizeof(pver) - 1, pver, NULL);
    fprintf(stderr, "[bridge] SELECTED platform: %s (%s)\n", pname, pver);

    g_platform_token = token_new(TK_PLATFORM, g_platform);

    err = clGetDeviceIDs(g_platform, CL_DEVICE_TYPE_GPU, MAX_DEVICES,
                         g_devices, &g_ndevices);
    if (err != CL_SUCCESS || g_ndevices == 0)
        die("no NVIDIA GPU device on selected platform");
    for (cl_uint i = 0; i < g_ndevices; ++i) {
        char dname[256] = {0};
        clGetDeviceInfo(g_devices[i], CL_DEVICE_NAME, sizeof(dname) - 1,
                        dname, NULL);
        g_device_tokens[i] = token_new(TK_DEVICE, g_devices[i]);
        fprintf(stderr, "[bridge] SELECTED device[%u]: %s (token 0x%llx)\n",
                i, dname, (unsigned long long)g_device_tokens[i]);
    }
}

/* ---- reply helpers ----------------------------------------------------- */
static void put_handle_reply(oclb_buf *rep, uint64_t token, cl_int err)
{
    oclb_b_u64(rep, token);
    oclb_b_u32(rep, (uint32_t)(int32_t)err);
}

/* Info queries reply with u64 size_ret followed by a length-prefixed blob.
 * Each opcode builds that reply inline (see below). */
static void info_reply_pre(oclb_buf *rep, size_t size_ret)
{
    oclb_b_u64(rep, (uint64_t)size_ret);
}

/* ---- request dispatch --------------------------------------------------- */
static int dispatch(uint32_t op, oclb_cur *c, oclb_buf *rep, int *status)
{
    *status = CL_INVALID_VALUE;

    switch (op) {
    /* ---- enumeration --------------------------------------------------- */
    case OCLB_OP_GET_PLATFORM_IDS: {
        (void)oclb_g_u32(c);            /* num_entries */
        (void)oclb_g_u32(c);            /* have_list */
        (void)oclb_g_u32(c);            /* have_count */
        if (c->err) break;
        oclb_b_u32(rep, 1);             /* count */
        oclb_b_u32(rep, 1);             /* token count */
        oclb_b_u64(rep, g_platform_token);
        *status = CL_SUCCESS;
        return 0;
    }
    case OCLB_OP_GET_DEVICE_IDS: {
        uint64_t plat_tok = oclb_g_u64(c);
        uint64_t dtype = oclb_g_u64(c);
        (void)oclb_g_u32(c);            /* num_entries */
        (void)oclb_g_u32(c);            /* have_list */
        (void)oclb_g_u32(c);            /* have_count */
        if (c->err) break;
        if (plat_tok && !token_get(plat_tok, TK_PLATFORM)) break;
        /* Only devices of the selected NVIDIA platform are ever exposed. */
        cl_uint n = 0;
        cl_int err = clGetDeviceIDs(g_platform, (cl_device_type)dtype,
                                    MAX_DEVICES, g_devices, &n);
        if (err != CL_SUCCESS && err != CL_DEVICE_NOT_FOUND) {
            *status = err;
            return 0;
        }
        if (err == CL_DEVICE_NOT_FOUND)
            n = 0;
        /* Refresh tokens for devices returned by this query. */
        uint64_t toks[MAX_DEVICES];
        for (cl_uint i = 0; i < n && i < MAX_DEVICES; ++i) {
            toks[i] = token_new(TK_DEVICE, g_devices[i]);
            g_device_tokens[i] = toks[i];
        }
        oclb_b_u32(rep, n);
        oclb_b_u32(rep, n);
        for (cl_uint i = 0; i < n; ++i)
            oclb_b_u64(rep, toks[i]);
        *status = CL_SUCCESS;
        return 0;
    }

    /* ---- variable-size info queries ----------------------------------- */
    case OCLB_OP_GET_PLATFORM_INFO:
    case OCLB_OP_GET_DEVICE_INFO:
    case OCLB_OP_GET_PROGRAM_BUILD_INFO: {
        uint64_t handle = oclb_g_u64(c);
        uint64_t dev_tok = 0;
        uint32_t pname;
        if (op == OCLB_OP_GET_PROGRAM_BUILD_INFO)
            dev_tok = oclb_g_u64(c);
        pname = oclb_g_u32(c);
        uint64_t size64 = oclb_g_u64(c);
        uint32_t have_value = oclb_g_u32(c);
        size_t size = (size_t)size64;
        if (c->err) break;

        cl_int err = CL_INVALID_VALUE;
        size_t ret = 0;
        void *value = (have_value && size) ? calloc(1, size) : NULL;
        if (have_value && size && !value) {
            *status = CL_OUT_OF_HOST_MEMORY;
            return 0;
        }
        if (op == OCLB_OP_GET_PLATFORM_INFO) {
            cl_platform_id p = token_get(handle, TK_PLATFORM);
            if (p)
                err = clGetPlatformInfo(p, (cl_platform_info)pname,
                                        size, value, &ret);
        } else if (op == OCLB_OP_GET_DEVICE_INFO) {
            cl_device_id d = token_get(handle, TK_DEVICE);
            if (d)
                err = clGetDeviceInfo(d, (cl_device_info)pname,
                                      size, value, &ret);
        } else {
            cl_program p = token_get(handle, TK_PROGRAM);
            cl_device_id d = dev_tok ? token_get(dev_tok, TK_DEVICE)
                                     : (g_ndevices ? g_devices[0] : NULL);
            if (p)
                err = clGetProgramBuildInfo(p, d,
                                            (cl_program_build_info)pname,
                                            size, value, &ret);
        }
        info_reply_pre(rep, ret);
        if (err == CL_SUCCESS && value && ret)
            oclb_b_blob(rep, value, ret < size ? (uint64_t)ret : (uint64_t)size);
        else
            oclb_b_u64(rep, 0);
        free(value);
        *status = err;
        return 0;
    }

    /* ---- object creation ---------------------------------------------- */
    case OCLB_OP_CREATE_CONTEXT: {
        uint32_t nprops = oclb_g_u32(c);
        uint64_t *raw = nprops ? malloc((size_t)nprops * sizeof(uint64_t)) : NULL;
        if (nprops && !raw)
            die("OOM in CREATE_CONTEXT");
        for (uint32_t i = 0; i < nprops; ++i)
            raw[i] = oclb_g_u64(c);
        uint32_t ndev = oclb_g_u32(c);
        uint64_t *dtoks = ndev ? malloc((size_t)ndev * sizeof(uint64_t)) : NULL;
        if (ndev && !dtoks)
            die("OOM in CREATE_CONTEXT");
        for (uint32_t i = 0; i < ndev; ++i)
            dtoks[i] = oclb_g_u64(c);
        (void)oclb_g_u32(c);            /* have_notify */
        if (c->err) { free(raw); free(dtoks); break; }

        cl_context_properties *props = NULL;
        if (nprops) {
            props = calloc((size_t)nprops + 1, sizeof(*props));
            if (!props)
                die("OOM in CREATE_CONTEXT");
            for (uint32_t i = 0; i < nprops; ++i) {
                props[i] = (cl_context_properties)(intptr_t)raw[i];
                /* CL_CONTEXT_PLATFORM: guest token -> real platform */
                if (i + 1 < nprops && raw[i] == CL_CONTEXT_PLATFORM) {
                    cl_platform_id p = token_get(raw[i + 1], TK_PLATFORM);
                    if (p)
                        props[i + 1] = (cl_context_properties)(intptr_t)p;
                    ++i;
                }
            }
        }
        cl_device_id *devs = ndev ? calloc(ndev, sizeof(*devs)) : NULL;
        int bad = 0;
        for (uint32_t i = 0; i < ndev; ++i) {
            devs[i] = token_get(dtoks[i], TK_DEVICE);
            if (!devs[i]) bad = 1;
        }
        cl_int err = CL_INVALID_VALUE;
        uint64_t tok = 0;
        if (!bad) {
            cl_context ctx = clCreateContext(props, ndev, devs, NULL, NULL, &err);
            tok = token_new(TK_CONTEXT, ctx);
        }
        put_handle_reply(rep, tok, err);
        *status = CL_SUCCESS;
        free(raw); free(dtoks); free(props); free(devs);
        return 0;
    }

    case OCLB_OP_CREATE_BUFFER: {
        uint64_t ctx_tok = oclb_g_u64(c);
        uint64_t flags = oclb_g_u64(c);
        uint64_t size = oclb_g_u64(c);
        uint32_t have_host = oclb_g_u32(c);
        uint64_t n = 0;
        const uint8_t *data = oclb_g_blob(c, &n);
        if (c->err) break;
        cl_context ctx = token_get(ctx_tok, TK_CONTEXT);
        if (!ctx) break;
        void *host = NULL;
        cl_mem_flags f = (cl_mem_flags)flags;
        if (have_host && n) {
            host = malloc((size_t)n);
            if (!host) { *status = CL_OUT_OF_HOST_MEMORY; return 0; }
            memcpy(host, data, (size_t)n);
            /* USE_HOST_PTR implies coherent CPU memory; the RTX has no such
             * guarantee for guest pointers, so copy instead. */
            f = (f & ~(cl_mem_flags)CL_MEM_USE_HOST_PTR) | CL_MEM_COPY_HOST_PTR;
        }
        cl_int err;
        cl_mem m = clCreateBuffer(ctx, f, (size_t)size, host, &err);
        uint64_t tok = token_new(TK_MEM, m);
        put_handle_reply(rep, tok, err);
        free(host);
        *status = CL_SUCCESS;
        return 0;
    }

    case OCLB_OP_CREATE_PROGRAM_WITH_SOURCE: {
        uint64_t ctx_tok = oclb_g_u64(c);
        uint32_t count = oclb_g_u32(c);
        if (c->err) break;
        char **strings = count ? calloc(count, sizeof(*strings)) : NULL;
        size_t *lens = count ? calloc(count, sizeof(*lens)) : NULL;
        if (count && (!strings || !lens)) die("OOM in CREATE_PROGRAM");
        for (uint32_t i = 0; i < count; ++i) {
            uint64_t n = 0;
            const uint8_t *d = oclb_g_blob(c, &n);
            if (c->err || !d) break;
            strings[i] = malloc((size_t)n + 1);
            if (!strings[i]) die("OOM in CREATE_PROGRAM");
            memcpy(strings[i], d, (size_t)n);
            strings[i][n] = '\0';
            lens[i] = (size_t)n;
        }
        if (c->err) { for (uint32_t i=0;i<count;++i) free(strings[i]); free(strings); free(lens); break; }
        cl_context ctx = token_get(ctx_tok, TK_CONTEXT);
        cl_int err = CL_INVALID_VALUE;
        cl_program p = NULL;
        if (ctx)
            p = clCreateProgramWithSource(ctx, count,
                                          (const char **)strings, lens, &err);
        uint64_t tok = token_new(TK_PROGRAM, p);
        put_handle_reply(rep, tok, err);
        *status = CL_SUCCESS;
        for (uint32_t i = 0; i < count; ++i) free(strings[i]);
        free(strings); free(lens);
        return 0;
    }

    case OCLB_OP_BUILD_PROGRAM: {
        uint64_t prog_tok = oclb_g_u64(c);
        uint32_t ndev = oclb_g_u32(c);
        uint64_t *dtoks = ndev ? malloc((size_t)ndev * sizeof(uint64_t)) : NULL;
        if (ndev && !dtoks) die("OOM in BUILD_PROGRAM");
        for (uint32_t i = 0; i < ndev; ++i)
            dtoks[i] = oclb_g_u64(c);
        uint64_t on = 0;
        const uint8_t *opts = oclb_g_blob(c, &on);
        if (c->err) { free(dtoks); break; }
        cl_program p = token_get(prog_tok, TK_PROGRAM);
        cl_device_id *devs = ndev ? calloc(ndev, sizeof(*devs)) : NULL;
        int bad = 0;
        for (uint32_t i = 0; i < ndev; ++i) {
            devs[i] = token_get(dtoks[i], TK_DEVICE);
            if (!devs[i]) bad = 1;
        }
        char *options = on ? malloc((size_t)on + 1) : NULL;
        if (on && !options) die("OOM in BUILD_PROGRAM");
        if (options) { memcpy(options, opts, (size_t)on); options[on] = '\0'; }
        cl_int err = CL_INVALID_VALUE;
        if (p && !bad)
            err = clBuildProgram(p, ndev, devs,
                                 options && *options ? options : NULL,
                                 NULL, NULL);
        if (err != CL_SUCCESS) {
            char log[8192] = {0};
            cl_device_id d = ndev && devs[0] ? devs[0]
                           : (g_ndevices ? g_devices[0] : NULL);
            if (p && d)
                clGetProgramBuildInfo(p, d, CL_PROGRAM_BUILD_LOG,
                                      sizeof(log) - 1, log, NULL);
            fprintf(stderr, "[bridge] clBuildProgram failed (%d):\n%s\n",
                    err, log);
        } else if (g_verbose) {
            fprintf(stderr, "[bridge] clBuildProgram OK\n");
        }
        *status = err;
        free(dtoks); free(devs); free(options);
        return 0;
    }

    case OCLB_OP_CREATE_KERNEL: {
        uint64_t prog_tok = oclb_g_u64(c);
        uint64_t nn = 0;
        const uint8_t *name = oclb_g_blob(c, &nn);
        if (c->err || !name) break;
        cl_program p = token_get(prog_tok, TK_PROGRAM);
        char *kname = malloc((size_t)nn + 1);
        if (!kname) die("OOM in CREATE_KERNEL");
        memcpy(kname, name, (size_t)nn);
        kname[nn] = '\0';
        cl_int err = CL_INVALID_VALUE;
        cl_kernel k = NULL;
        if (p) k = clCreateKernel(p, kname, &err);
        uint64_t tok = token_new(TK_KERNEL, k);
        put_handle_reply(rep, tok, err);
        *status = CL_SUCCESS;
        free(kname);
        return 0;
    }

    case OCLB_OP_SET_KERNEL_ARG: {
        uint64_t kern_tok = oclb_g_u64(c);
        uint32_t index = oclb_g_u32(c);
        uint64_t arg_size = oclb_g_u64(c);
        uint32_t have_arg = oclb_g_u32(c);
        uint64_t n = 0;
        const uint8_t *data = oclb_g_blob(c, &n);
        if (c->err) break;
        cl_kernel k = token_get(kern_tok, TK_KERNEL);
        if (!k) break;
        const void *arg = NULL;
        cl_mem mem_obj;
        if (have_arg && data && n) {
            arg = data;
            /* A cl_mem kernel argument arrives as an 8-byte token.  Translate
             * it to the real cl_mem.  Tokens are prefixed with 0x4F4C..., so
             * a plain scalar will practically never be mistaken for one. */
            if (n == sizeof(uint64_t)) {
                uint64_t maybe;
                memcpy(&maybe, data, sizeof(maybe));
                token_entry *e = token_find_id(maybe);
                if (e && e->type == TK_MEM) {
                    mem_obj = (cl_mem)e->obj;
                    arg = &mem_obj;
                }
            }
        }
        *status = clSetKernelArg(k, index, (size_t)arg_size, arg);
        return 0;
    }

    case OCLB_OP_CREATE_COMMAND_QUEUE: {
        uint64_t ctx_tok = oclb_g_u64(c);
        uint64_t dev_tok = oclb_g_u64(c);
        uint64_t props = oclb_g_u64(c);
        if (c->err) break;
        cl_context ctx = token_get(ctx_tok, TK_CONTEXT);
        cl_device_id dev = token_get(dev_tok, TK_DEVICE);
        cl_int err = CL_INVALID_VALUE;
        cl_command_queue q = NULL;
        if (ctx && dev)
            q = clCreateCommandQueue(ctx, dev,
                                     (cl_command_queue_properties)props, &err);
        uint64_t tok = token_new(TK_QUEUE, q);
        put_handle_reply(rep, tok, err);
        *status = CL_SUCCESS;
        return 0;
    }

    /* ---- enqueue / synchronisation ------------------------------------ */
    case OCLB_OP_ENQUEUE_WRITE_BUFFER: {
        uint64_t q_tok = oclb_g_u64(c), m_tok = oclb_g_u64(c);
        (void)oclb_g_u32(c);            /* blocking_write */
        uint64_t off = oclb_g_u64(c), cb = oclb_g_u64(c);
        uint32_t nwait = oclb_g_u32(c);
        uint32_t have_event = oclb_g_u32(c);
        uint64_t n = 0;
        const uint8_t *data = oclb_g_blob(c, &n);
        if (c->err) break;
        if (nwait || have_event)
            fprintf(stderr, "[bridge] WARNING: events in write ignored\n");
        cl_command_queue q = token_get(q_tok, TK_QUEUE);
        cl_mem m = token_get(m_tok, TK_MEM);
        if (!q || !m) break;
        /* Always blocking: keeps the guest buffer alive for the whole call. */
        *status = clEnqueueWriteBuffer(q, m, CL_TRUE, (size_t)off,
                                       (size_t)cb, data, 0, NULL, NULL);
        return 0;
    }

    case OCLB_OP_ENQUEUE_READ_BUFFER: {
        uint64_t q_tok = oclb_g_u64(c), m_tok = oclb_g_u64(c);
        (void)oclb_g_u32(c);            /* blocking_read */
        uint64_t off = oclb_g_u64(c), cb = oclb_g_u64(c);
        uint32_t nwait = oclb_g_u32(c);
        uint32_t have_event = oclb_g_u32(c);
        if (c->err) break;
        if (nwait || have_event)
            fprintf(stderr, "[bridge] WARNING: events in read ignored\n");
        cl_command_queue q = token_get(q_tok, TK_QUEUE);
        cl_mem m = token_get(m_tok, TK_MEM);
        if (!q || !m) break;
        void *buf = cb ? malloc((size_t)cb) : NULL;
        if (cb && !buf) { *status = CL_OUT_OF_HOST_MEMORY; return 0; }
        cl_int err = clEnqueueReadBuffer(q, m, CL_TRUE, (size_t)off,
                                         (size_t)cb, buf, 0, NULL, NULL);
        *status = err;
        oclb_b_blob(rep, buf, err == CL_SUCCESS && buf ? cb : 0);
        free(buf);
        return 0;
    }

    case OCLB_OP_ENQUEUE_NDRANGE_KERNEL: {
        uint64_t q_tok = oclb_g_u64(c), k_tok = oclb_g_u64(c);
        uint32_t dim = oclb_g_u32(c);
        uint32_t have_off = oclb_g_u32(c);
        size_t offs[3], gs[3], ls[3];
        for (int i = 0; i < 3; ++i) offs[i] = (size_t)oclb_g_u64(c);
        for (int i = 0; i < 3; ++i) gs[i] = (size_t)oclb_g_u64(c);
        uint32_t have_local = oclb_g_u32(c);
        for (int i = 0; i < 3; ++i) ls[i] = (size_t)oclb_g_u64(c);
        uint32_t nwait = oclb_g_u32(c);
        uint32_t have_event = oclb_g_u32(c);
        if (c->err) break;
        if (nwait || have_event)
            fprintf(stderr, "[bridge] WARNING: events in NDRange ignored\n");
        cl_command_queue q = token_get(q_tok, TK_QUEUE);
        cl_kernel k = token_get(k_tok, TK_KERNEL);
        if (!q || !k) break;
        if (dim > 3) { *status = CL_INVALID_WORK_DIMENSION; return 0; }
        /* Measure the enqueue+finish window the guest actually observes.  In
         * `full` mode oclb_perf_* are no-ops, so this is purely diagnostic. */
        double t0 = oclb_now_ms();
        cl_int err = clEnqueueNDRangeKernel(q, k, dim,
                                            have_off ? offs : NULL,
                                            gs, have_local ? ls : NULL,
                                            0, NULL, NULL);
        double native_ms = 0.0, extra_ms = 0.0;
        if (err == CL_SUCCESS) {
            err = clFinish(q);   /* synchronous execution model */
            native_ms = oclb_now_ms() - t0;
            extra_ms = oclb_perf_extra_ms(&g_perf, native_ms);
            /* Deliberately AFTER clFinish and BEFORE the RPC reply: the ARM
             * client sees native kernel time + synthetic Mali-like latency.
             * No buffer contents or return values are modified. */
            oclb_perf_delay(&g_perf, native_ms);
        }
        if (g_verbose)
            fprintf(stderr, "[bridge] NDRange dim=%u g=(%zu,%zu,%zu) "
                    "native_ms=%.4f synth_extra_ms=%.4f -> %d\n",
                    dim, gs[0], gs[1], gs[2], native_ms, extra_ms, err);
        *status = err;
        return 0;
    }

    case OCLB_OP_FINISH: {
        uint64_t q_tok = oclb_g_u64(c);
        if (c->err) break;
        cl_command_queue q = token_get(q_tok, TK_QUEUE);
        if (!q) break;
        *status = clFinish(q);
        return 0;
    }

    /* ---- release / retain ---------------------------------------------- */
    case OCLB_OP_RELEASE_CONTEXT:
    case OCLB_OP_RELEASE_PROGRAM:
    case OCLB_OP_RELEASE_KERNEL:
    case OCLB_OP_RELEASE_MEM_OBJECT:
    case OCLB_OP_RELEASE_COMMAND_QUEUE:
    case OCLB_OP_RELEASE_DEVICE:
    case OCLB_OP_RETAIN_DEVICE: {
        uint64_t tok = oclb_g_u64(c);
        if (c->err) break;
        token_entry *e = token_find_id(tok);
        if (!e) {
            fprintf(stderr, "[bridge] release of unknown token 0x%llx\n",
                    (unsigned long long)tok);
            *status = CL_INVALID_VALUE;
            return 0;
        }
        cl_int err = CL_SUCCESS;
        switch (op) {
        case OCLB_OP_RELEASE_CONTEXT:
            err = clReleaseContext((cl_context)e->obj); break;
        case OCLB_OP_RELEASE_PROGRAM:
            err = clReleaseProgram((cl_program)e->obj); break;
        case OCLB_OP_RELEASE_KERNEL:
            err = clReleaseKernel((cl_kernel)e->obj); break;
        case OCLB_OP_RELEASE_MEM_OBJECT:
            err = clReleaseMemObject((cl_mem)e->obj); break;
        case OCLB_OP_RELEASE_COMMAND_QUEUE:
            err = clReleaseCommandQueue((cl_command_queue)e->obj); break;
        case OCLB_OP_RETAIN_DEVICE:
            err = clRetainDevice((cl_device_id)e->obj);
            if (err == CL_SUCCESS) e->dev_refs++;
            break;
        case OCLB_OP_RELEASE_DEVICE:
            /* Device tokens own one synthetic reference each; never let a
             * guest release destroy a device that the server still uses. */
            if (e->dev_refs > 0) {
                err = clReleaseDevice((cl_device_id)e->obj);
                if (err == CL_SUCCESS) e->dev_refs--;
            } else {
                fprintf(stderr, "[bridge] extra clReleaseDevice ignored\n");
            }
            break;
        default: break;
        }
        if (op != OCLB_OP_RETAIN_DEVICE && op != OCLB_OP_RELEASE_DEVICE)
            token_drop(tok);
        *status = err;
        return 0;
    }

    default:
        fprintf(stderr, "[bridge] unsupported opcode %u\n", op);
        *status = CL_INVALID_OPERATION;
        return 0;
    }

    fprintf(stderr, "[bridge] malformed request opcode %u\n", op);
    *status = CL_INVALID_VALUE;
    return 0;
}

/* ---- server plumbing ---------------------------------------------------- */
static void cleanup_path(void)
{
    if (g_path_fd >= 0) {
        close(g_path_fd);
        g_path_fd = -1;
    }
    if (g_abstract_fd >= 0) {
        close(g_abstract_fd);
        g_abstract_fd = -1;
    }
    unlink(OCLB_FS_PATH);
}

static void on_signal(int sig)
{
    (void)sig;
    cleanup_path();
    _exit(0);
}

static int make_listener(int abstract)
{
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof(sa));
    sa.sun_family = AF_UNIX;
    socklen_t alen;
    if (abstract) {
        size_t nl = strlen(OCLB_ABSTRACT_NAME);
        memcpy(sa.sun_path + 1, OCLB_ABSTRACT_NAME, nl);
        alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + nl);
    } else {
        strncpy(sa.sun_path, OCLB_FS_PATH, sizeof(sa.sun_path) - 1);
        unlink(OCLB_FS_PATH);
        alen = (socklen_t)sizeof(sa);
    }
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (bind(fd, (struct sockaddr *)&sa, alen) || listen(fd, 16)) {
        close(fd);
        return -1;
    }
    return fd;
}

/* The shim keeps one persistent connection and pipelines many calls over it.
 * Serve frames until the guest closes the socket (or a frame is malformed). */
static void serve_client(int fd)
{
    for (;;) {
        uint32_t op = 0, seq = 0, kind = 0;
        oclb_buf req = {0}, rep = {0};

        if (oclb_recv_frame(fd, &kind, &seq, &req))
            break;              /* EOF or malformed frame */
        op = kind;

        oclb_cur c;
        oclb_c_init(&c, req.buf, req.len);
        int status = CL_INVALID_VALUE;
        (void)dispatch(op, &c, &rep, &status);
        if (c.err && !rep.len) {
            fprintf(stderr, "[bridge] malformed payload for opcode %u\n", op);
            status = CL_INVALID_VALUE;
        }
        if (oclb_send_frame(fd, (uint32_t)(int32_t)status, seq, &rep)) {
            fprintf(stderr, "[bridge] failed to send reply\n");
            oclb_b_free(&req);
            oclb_b_free(&rep);
            break;
        }
        if (g_verbose && op != OCLB_OP_ENQUEUE_NDRANGE_KERNEL)
            fprintf(stderr, "[bridge] op=%u seq=%u status=%d\n",
                    op, seq, status);

        oclb_b_free(&req);
        oclb_b_free(&rep);
    }
    close(fd);
}

int main(void)
{
    setvbuf(stderr, NULL, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    atexit(cleanup_path);

    g_verbose = getenv("OCLB_VERBOSE") && getenv("OCLB_VERBOSE")[0] == '1';
    oclb_perf_init(&g_perf);   /* logs perf_mode=full|mali exactly once */
    select_nvidia();

    g_abstract_fd = make_listener(1);
    g_path_fd = make_listener(0);
    if (g_abstract_fd < 0 && g_path_fd < 0)
        die("cannot create abstract or filesystem Unix socket");
    if (g_abstract_fd < 0)
        fprintf(stderr, "[bridge] abstract socket unavailable; using %s\n",
                OCLB_FS_PATH);
    else if (g_path_fd < 0)
        fprintf(stderr, "[bridge] filesystem socket unavailable; abstract only\n");
    fprintf(stderr, "[bridge] listening (abstract=%s path=%s), pid=%d\n",
            OCLB_ABSTRACT_NAME, OCLB_FS_PATH, (int)getpid());

    for (;;) {
        fd_set set;
        FD_ZERO(&set);
        int maxfd = -1;
        if (g_abstract_fd >= 0) { FD_SET(g_abstract_fd, &set); maxfd = g_abstract_fd; }
        if (g_path_fd >= 0) {
            FD_SET(g_path_fd, &set);
            if (g_path_fd > maxfd) maxfd = g_path_fd;
        }
        if (select(maxfd + 1, &set, NULL, NULL, NULL) < 0) {
            if (errno == EINTR)
                continue;
            die("select failed");
        }
        int fd = (g_abstract_fd >= 0 && FD_ISSET(g_abstract_fd, &set))
                 ? accept(g_abstract_fd, NULL, NULL) : -1;
        if (fd < 0 && g_path_fd >= 0 && FD_ISSET(g_path_fd, &set))
            fd = accept(g_path_fd, NULL, NULL);
        if (fd >= 0)
            serve_client(fd);
    }
}
