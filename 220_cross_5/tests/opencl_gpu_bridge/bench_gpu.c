/*
 * bench_gpu.c - measure synthetic OpenCL kernels on the same NVIDIA device the
 * bridge selects, and report native + perf-emulated per-kernel timings.
 *
 * Build/run (x86-64 host, no tracker involved):
 *   cmake -S Software/tests/opencl_gpu_bridge -B /tmp/opencode/ocl-bridge-build
 *   cmake --build /tmp/opencode/ocl-bridge-build -j
 *   /tmp/opencode/ocl-bridge-build/bench_gpu                     # full mode
 *   OCLB_PERF_MODE=mali OCLB_GPU_SLOWDOWN=49.44 \
 *     /tmp/opencode/ocl-bridge-build/bench_gpu                   # Mali estimate
 *
 * Platform selection is deliberately the same "CL_PLATFORM_NAME contains
 * NVIDIA CUDA" rule used by host_server/gpu_server.c, so the profiler can
 * never silently measure Intel OpenCL or PoCL instead of the RTX 5070.
 *
 * Output: human-readable table on stderr, machine-readable JSON on stdout.
 */
#define _GNU_SOURCE
#include <CL/cl.h>

#include "host_server/gpu_server.h"

#include <stdio.h>
#include <stdlib.h>

#define VEC_N       (1u << 20)   /* 1,048,576 elements: 2,097,152 FLOP */
#define MAT_N       512          /* matrix order:       268,435,456 FLOP */
#define TILE        16
#define WARMUP      3
#define ITERS       20

static void die(const char *msg)
{
    fprintf(stderr, "[bench] FATAL: %s\n", msg);
    exit(2);
}

static void check(cl_int err, const char *what)
{
    if (err != CL_SUCCESS) {
        fprintf(stderr, "[bench] %s failed (cl_int=%d)\n", what, (int)err);
        exit(2);
    }
}

static double median_ms(double *v, int n)
{
    int i, j;
    for (i = 1; i < n; ++i) {
        double x = v[i];
        for (j = i; j > 0 && v[j - 1] > x; --j)
            v[j] = v[j - 1];
        v[j] = x;
    }
    return v[n / 2];
}

static cl_platform_id select_nvidia(char *name, size_t cap)
{
    cl_platform_id plats[16], chosen = NULL;
    cl_uint n = 0;
    check(clGetPlatformIDs(16, plats, &n), "clGetPlatformIDs");
    if (!n)
        die("no OpenCL platforms");
    for (cl_uint i = 0; i < n; ++i) {
        char pname[256] = {0};
        clGetPlatformInfo(plats[i], CL_PLATFORM_NAME, sizeof(pname) - 1,
                          pname, NULL);
        fprintf(stderr, "[bench] platform[%u]: %s\n", i, pname);
        if (strstr(pname, "NVIDIA CUDA")) {
            chosen = plats[i];
            snprintf(name, cap, "%s", pname);
        }
    }
    if (!chosen)
        die("no platform with \"NVIDIA CUDA\" in CL_PLATFORM_NAME");
    return chosen;
}

static cl_device_id select_gpu(cl_platform_id plat, char *name, size_t cap)
{
    cl_device_id devs[16];
    cl_uint n = 0;
    cl_int err = clGetDeviceIDs(plat, CL_DEVICE_TYPE_GPU, 16, devs, &n);
    if ((err != CL_SUCCESS && err != CL_DEVICE_NOT_FOUND) || !n)
        die("no NVIDIA GPU device on selected platform");
    clGetDeviceInfo(devs[0], CL_DEVICE_NAME, cap - 1, name, NULL);
    return devs[0];
}

static cl_program build(cl_context ctx, cl_device_id dev, const char *src,
                        const char *label)
{
    cl_int err;
    cl_program p = clCreateProgramWithSource(ctx, 1, &src, NULL, &err);
    check(err, "clCreateProgramWithSource");
    err = clBuildProgram(p, 1, &dev, NULL, NULL, NULL);
    if (err != CL_SUCCESS) {
        char log[8192] = {0};
        clGetProgramBuildInfo(p, dev, CL_PROGRAM_BUILD_LOG,
                              sizeof(log) - 1, log, NULL);
        fprintf(stderr, "[bench] %s build failed (%d):\n%s\n", label,
                (int)err, log);
        exit(2);
    }
    return p;
}

/* Time ITERS launches after WARMUP warm launches.  Device time comes from
 * clGetEventProfilingInfo when the queue supports it; host time is the
 * enqueue+clFinish window (the same window gpu_server measures). */
static void time_kernel(cl_command_queue q, cl_kernel k, cl_uint dim,
                        const size_t *gws, const size_t *lws, int profiling,
                        int iters, double *dev_ms, double *host_ms)
{
    for (int i = 0; i < iters; ++i) {
        cl_event ev = NULL;
        double h0 = oclb_now_ms();
        check(clEnqueueNDRangeKernel(q, k, dim, NULL, gws, lws,
                                     0, NULL, profiling ? &ev : NULL),
              "clEnqueueNDRangeKernel");
        check(clFinish(q), "clFinish");
        double h1 = oclb_now_ms();
        host_ms[i] = h1 - h0;
        dev_ms[i] = h1 - h0;
        if (profiling && ev) {
            cl_ulong st = 0, en = 0;
            cl_int e1 = clGetEventProfilingInfo(ev, CL_PROFILING_COMMAND_START,
                                                sizeof(st), &st, NULL);
            cl_int e2 = clGetEventProfilingInfo(ev, CL_PROFILING_COMMAND_END,
                                                sizeof(en), &en, NULL);
            if (e1 == CL_SUCCESS && e2 == CL_SUCCESS && en >= st)
                dev_ms[i] = (double)(en - st) / 1000000.0;
            clReleaseEvent(ev);
        }
    }
}

static const char VEC_SRC[] =
    "__kernel void vec_add(__global const float *a,\n"
    "                      __global const float *b,\n"
    "                      __global float *c)\n"
    "{\n"
    "    size_t i = get_global_id(0);\n"
    "    c[i] = a[i] * b[i] + c[i];\n"
    "}\n";

static const char MAT_SRC[] =
    "#define TILE 16\n"
    "__kernel void matmul(__global const float *a,\n"
    "                     __global const float *b,\n"
    "                     __global float *c,\n"
    "                     const int n)\n"
    "{\n"
    "    int gx = get_global_id(0), gy = get_global_id(1);\n"
    "    int lx = get_local_id(0), ly = get_local_id(1);\n"
    "    __local float at[TILE][TILE], bt[TILE][TILE];\n"
    "    float acc = 0.0f;\n"
    "    for (int t = 0; t < n / TILE; ++t) {\n"
    "        at[ly][lx] = a[gy * n + t * TILE + lx];\n"
    "        bt[ly][lx] = b[(t * TILE + ly) * n + gx];\n"
    "        barrier(CLK_LOCAL_MEM_FENCE);\n"
    "        for (int k = 0; k < TILE; ++k)\n"
    "            acc += at[ly][k] * bt[k][lx];\n"
    "        barrier(CLK_LOCAL_MEM_FENCE);\n"
    "    }\n"
    "    c[gy * n + gx] = acc;\n"
    "}\n";

int main(void)
{
    static oclb_perf_cfg perf;   /* same parsing/logging as gpu_server */
    char pname[256] = {0}, dname[256] = {0};
    cl_platform_id plat;
    cl_device_id dev;
    cl_context ctx;
    cl_command_queue q;
    cl_program pvec, pmat;
    cl_kernel kvec, kmat;
    cl_mem va, vb, vc, ma, mb, mc;
    cl_int err;
    int profiling = 1;
    double dev_a[ITERS], host_a[ITERS], dev_b[ITERS], host_b[ITERS];
    double scratch_d[WARMUP], scratch_h[WARMUP];

    oclb_perf_init(&perf);
    plat = select_nvidia(pname, sizeof(pname));
    dev = select_gpu(plat, dname, sizeof(dname));
    fprintf(stderr, "[bench] SELECTED device: %s\n", dname);

    ctx = clCreateContext(NULL, 1, &dev, NULL, NULL, &err);
    check(err, "clCreateContext");

    /* Same queue property the tracker would need for event-based timing. */
    q = clCreateCommandQueue(ctx, dev, CL_QUEUE_PROFILING_ENABLE, &err);
    if (err != CL_SUCCESS) {
        profiling = 0;
        q = clCreateCommandQueue(ctx, dev, 0, &err);
        check(err, "clCreateCommandQueue (fallback)");
    }

    /* ---- kernel 1: 1M-element vector math ------------------------------ */
    pvec = build(ctx, dev, VEC_SRC, "vec_add");
    kvec = clCreateKernel(pvec, "vec_add", &err);
    check(err, "clCreateKernel(vec_add)");
    {
        float *a = malloc(VEC_N * sizeof(float));
        float *b = malloc(VEC_N * sizeof(float));
        float *c = malloc(VEC_N * sizeof(float));
        float out[4] = {0};
        if (!a || !b || !c)
            die("OOM in vec buffers");
        for (unsigned i = 0; i < VEC_N; ++i) {
            a[i] = (float)(i % 17) * 0.01f;
            b[i] = (float)(i % 23) * 0.02f;
            c[i] = 1.0f;
        }
        va = clCreateBuffer(ctx, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                            VEC_N * sizeof(float), a, &err);
        check(err, "clCreateBuffer(va)");
        vb = clCreateBuffer(ctx, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                            VEC_N * sizeof(float), b, &err);
        check(err, "clCreateBuffer(vb)");
        vc = clCreateBuffer(ctx, CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR,
                            VEC_N * sizeof(float), c, &err);
        check(err, "clCreateBuffer(vc)");
        check(clSetKernelArg(kvec, 0, sizeof(va), &va), "set vec arg 0");
        check(clSetKernelArg(kvec, 1, sizeof(vb), &vb), "set vec arg 1");
        check(clSetKernelArg(kvec, 2, sizeof(vc), &vc), "set vec arg 2");
        size_t gws = VEC_N, lws = 256;
        time_kernel(q, kvec, 1, &gws, &lws, profiling, WARMUP,
                    scratch_d, scratch_h);
        time_kernel(q, kvec, 1, &gws, &lws, profiling, ITERS, dev_a, host_a);
        check(clEnqueueReadBuffer(q, vc, CL_TRUE, 0, sizeof(out), out,
                                  0, NULL, NULL), "read vec result");
        float expect = a[0] * b[0] + 1.0f;
        if (out[0] != expect) {
            fprintf(stderr, "[bench] vec_add CHECK: FAIL (%g != %g)\n",
                    out[0], expect);
            exit(1);
        }
        free(a); free(b); free(c);
    }

    /* ---- kernel 2: 512x512 tiled matrix multiply ----------------------- */
    pmat = build(ctx, dev, MAT_SRC, "matmul");
    kmat = clCreateKernel(pmat, "matmul", &err);
    check(err, "clCreateKernel(matmul)");
    {
        size_t nelem = (size_t)MAT_N * MAT_N;
        float *a = malloc(nelem * sizeof(float));
        float *b = malloc(nelem * sizeof(float));
        float *c = malloc(nelem * sizeof(float));
        float out[4] = {0};
        if (!a || !b || !c)
            die("OOM in mat buffers");
        for (size_t i = 0; i < nelem; ++i) {
            a[i] = (float)(i % 17) * 0.01f;
            b[i] = (float)(i % 23) * 0.02f;
            c[i] = 0.0f;
        }
        ma = clCreateBuffer(ctx, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                            nelem * sizeof(float), a, &err);
        check(err, "clCreateBuffer(ma)");
        mb = clCreateBuffer(ctx, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                            nelem * sizeof(float), b, &err);
        check(err, "clCreateBuffer(mb)");
        mc = clCreateBuffer(ctx, CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR,
                            nelem * sizeof(float), c, &err);
        check(err, "clCreateBuffer(mc)");
        cl_int n = MAT_N;
        check(clSetKernelArg(kmat, 0, sizeof(ma), &ma), "set mat arg 0");
        check(clSetKernelArg(kmat, 1, sizeof(mb), &mb), "set mat arg 1");
        check(clSetKernelArg(kmat, 2, sizeof(mc), &mc), "set mat arg 2");
        check(clSetKernelArg(kmat, 3, sizeof(n), &n), "set mat arg 3");
        size_t gws[2] = {MAT_N, MAT_N}, lws[2] = {TILE, TILE};
        time_kernel(q, kmat, 2, gws, lws, profiling, WARMUP,
                    scratch_d, scratch_h);
        time_kernel(q, kmat, 2, gws, lws, profiling, ITERS, dev_b, host_b);
        check(clEnqueueReadBuffer(q, mc, CL_TRUE, 0, sizeof(out), out,
                                  0, NULL, NULL), "read mat result");
        float expect = 0.0f;
        for (int k = 0; k < MAT_N; ++k)
            expect += a[k] * b[(size_t)k * MAT_N];
        if (out[0] != expect) {
            fprintf(stderr, "[bench] matmul CHECK: FAIL (%g != %g)\n",
                    out[0], expect);
            exit(1);
        }
        free(a); free(b); free(c);
    }

    double nv = median_ms(dev_a, ITERS), nh = median_ms(host_a, ITERS);
    double nm = median_ms(dev_b, ITERS), mh = median_ms(host_b, ITERS);
    long long vflops = 2LL * VEC_N;
    long long mflops = 2LL * MAT_N * MAT_N * MAT_N;
    double vsyn = nv + oclb_perf_extra_ms(&perf, nv);
    double msyn = nm + oclb_perf_extra_ms(&perf, nm);

    fprintf(stderr, "[bench] %s / %s, timing=%s, perf_mode=%s\n",
            pname, dname,
            profiling ? "clGetEventProfilingInfo" : "host clock around clFinish",
            perf.mode_mali ? "mali" : "full");
    fprintf(stderr, "[bench] kernel            native_ms   host_ms  "
            "GFLOPS   synthetic_ms  synth_GFLOPS\n");
    fprintf(stderr, "[bench] vec_add_1m      %10.4f %10.4f %8.2f "
            "%13.4f %12.2f\n", nv, nh, (double)vflops / (nv * 1000000.0),
            vsyn, (double)vflops / (vsyn * 1000000.0));
    fprintf(stderr, "[bench] matmul_512      %10.4f %10.4f %8.2f "
            "%13.4f %12.2f\n", nm, mh, (double)mflops / (nm * 1000000.0),
            msyn, (double)mflops / (msyn * 1000000.0));

    /* Machine-readable output for gpu_profile.json updates. */
    printf("{\n");
    printf("  \"platform\": \"%s\",\n", pname);
    printf("  \"device\": \"%s\",\n", dname);
    printf("  \"timing_source\": \"%s\",\n",
           profiling ? "clGetEventProfilingInfo" : "host clock around clFinish");
    printf("  \"perf_mode\": \"%s\",\n", perf.mode_mali ? "mali" : "full");
    printf("  \"slowdown\": {\"factor\": %.4f, \"fixed_us\": %lld, "
           "\"active\": %d},\n", perf.factor, perf.fixed_us, perf.active);
    printf("  \"kernels\": {\n");
    printf("    \"vec_add_1m\": {\"elements\": %u, \"flops\": %lld, "
           "\"native_ms\": %.6f, \"host_ms\": %.6f, \"gflops\": %.3f, "
           "\"synthetic_ms\": %.6f, \"synthetic_gflops\": %.3f, "
           "\"check\": \"PASS\"},\n",
           VEC_N, vflops, nv, nh, (double)vflops / (nv * 1000000.0),
           vsyn, (double)vflops / (vsyn * 1000000.0));
    printf("    \"matmul_512\": {\"order\": %d, \"flops\": %lld, "
           "\"native_ms\": %.6f, \"host_ms\": %.6f, \"gflops\": %.3f, "
           "\"synthetic_ms\": %.6f, \"synthetic_gflops\": %.3f, "
           "\"check\": \"PASS\"}\n",
           MAT_N, mflops, nm, mh, (double)mflops / (nm * 1000000.0),
           msyn, (double)mflops / (msyn * 1000000.0));
    printf("  }\n");
    printf("}\n");

    clReleaseKernel(kvec);
    clReleaseKernel(kmat);
    clReleaseProgram(pvec);
    clReleaseProgram(pmat);
    clReleaseMemObject(va);
    clReleaseMemObject(vb);
    clReleaseMemObject(vc);
    clReleaseMemObject(ma);
    clReleaseMemObject(mb);
    clReleaseMemObject(mc);
    clReleaseCommandQueue(q);
    clReleaseContext(ctx);
    return 0;
}
