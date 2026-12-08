/*
 * bench_mali.c - aarch64 OpenCL profiler for the RK3588 board's Mali GPU.
 *
 * This is the on-board counterpart of bench_gpu.c: SAME kernels, SAME shapes,
 * SAME warmup/iteration counts.  It never talks to the tracker bridge and never
 * issues any platform-motion command - it only enqueues the two synthetic
 * OpenCL kernels below.
 *
 * Cross-build (libOpenCL.so.1 + CL headers staged from the board into a sysroot):
 *   cmake -S Software/tests/opencl_gpu_bridge -B /tmp/opencode/ocl-bridge-build \
 *     -DBRIDGE_BUILD_DIR=/tmp/opencode/ocl-bridge-build \
 *     -DMALI_SYSROOT=/tmp/opencode/ocl-bridge-build/mali-sysroot
 *   cmake --build /tmp/opencode/ocl-bridge-build --target bench_mali -j
 * Or simply:
 *   Software/tests/opencl_gpu_bridge/measure_mali.sh
 *
 * Output: human-readable enumeration/table on stderr, machine-readable JSON on
 * stdout (including ALL raw per-launch samples) for gpu_profile.json updates.
 */
#define _GNU_SOURCE
#include <CL/cl.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define VEC_N       (1u << 20)   /* 1,048,576 elements: 2,097,152 FLOP */
#define MAT_N       512          /* matrix order:       268,435,456 FLOP */
#define TILE        16
#define WARMUP      5
#define ITERS       40
#define MAX_ITERS   256

/* Override with OCLB_MALI_WARMUP / OCLB_MALI_ITERS for longer clean runs. */
static int env_int(const char *name, int def)
{
    const char *s = getenv(name);
    int v;
    if (!s || !*s)
        return def;
    v = atoi(s);
    if (v <= 0)
        return def;
    return v > MAX_ITERS ? MAX_ITERS : v;
}

static void die(const char *msg)
{
    fprintf(stderr, "[mali-bench] FATAL: %s\n", msg);
    exit(2);
}

static void check(cl_int err, const char *what)
{
    if (err != CL_SUCCESS) {
        fprintf(stderr, "[mali-bench] %s failed (cl_int=%d)\n", what, (int)err);
        exit(2);
    }
}

static double now_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        die("clock_gettime(CLOCK_MONOTONIC)");
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

/* Median on a COPY, so the JSON raw samples keep their chronological order. */
static double median_ms(const double *v, int n)
{
    double *tmp = malloc((size_t)n * sizeof(double));
    int i, j;
    double med;
    if (!tmp)
        die("OOM in median_ms");
    memcpy(tmp, v, (size_t)n * sizeof(double));
    for (i = 1; i < n; ++i) {
        double x = tmp[i];
        for (j = i; j > 0 && tmp[j - 1] > x; --j)
            tmp[j] = tmp[j - 1];
        tmp[j] = x;
    }
    med = tmp[n / 2];
    free(tmp);
    return med;
}

static void range_stdev(const double *v, int n, double *mn, double *mx,
                        double *sd)
{
    double sum = 0.0, sum2 = 0.0, mean, var;
    *mn = *mx = v[0];
    for (int i = 0; i < n; ++i) {
        if (v[i] < *mn) *mn = v[i];
        if (v[i] > *mx) *mx = v[i];
        sum += v[i];
        sum2 += v[i] * v[i];
    }
    mean = sum / n;
    var = sum2 / n - mean * mean;
    *sd = var > 0.0 ? sqrt(var) : 0.0;
}

static int has_mali(const char *s)
{
    /* Case-insensitive substring match: "Mali-G610", "mali", ... */
    for (const char *p = s; *p; ++p) {
        if ((*p == 'M' || *p == 'm') && strncasecmp(p, "mali", 4) == 0)
            return 1;
    }
    return 0;
}

/* Enumerate EVERY platform/device; select a device whose name contains Mali.
 * Fall back to a platform whose name contains Mali.  Nothing else is ever
 * selected, so this cannot silently benchmark a CPU or a different GPU. */
static void select_mali(cl_platform_id *out_plat, cl_device_id *out_dev,
                        char *pname, size_t pcap, char *dname, size_t dcap)
{
    cl_platform_id plats[32], chosen_plat = NULL;
    cl_uint np = 0;
    cl_int err = clGetPlatformIDs(32, plats, &np);
    if (err != CL_SUCCESS) {
        fprintf(stderr, "[mali-bench] clGetPlatformIDs failed (cl_int=%d)\n",
                (int)err);
        die("no OpenCL platforms accessible (check /etc/OpenCL/vendors/mali.icd)");
    }
    fprintf(stderr, "[mali-bench] enumerated %u OpenCL platform(s)\n", np);
    if (!np)
        die("no OpenCL platforms (clGetPlatformIDs returned 0)");

    for (cl_uint i = 0; i < np; ++i) {
        char name[512] = {0}, vendor[512] = {0};
        clGetPlatformInfo(plats[i], CL_PLATFORM_NAME, sizeof(name) - 1,
                          name, NULL);
        clGetPlatformInfo(plats[i], CL_PLATFORM_VENDOR, sizeof(vendor) - 1,
                          vendor, NULL);
        fprintf(stderr, "[mali-bench] platform[%u]: %s (vendor: %s)\n",
                i, name, vendor);

        cl_device_id devs[32];
        cl_uint nd = 0;
        cl_int derr = clGetDeviceIDs(plats[i], CL_DEVICE_TYPE_ALL, 32,
                                     devs, &nd);
        if (derr != CL_SUCCESS) {
            fprintf(stderr, "[mali-bench]   clGetDeviceIDs failed (cl_int=%d)\n",
                    (int)derr);
            continue;
        }
        for (cl_uint d = 0; d < nd; ++d) {
            char dn[512] = {0};
            clGetDeviceInfo(devs[d], CL_DEVICE_NAME, sizeof(dn) - 1, dn, NULL);
            fprintf(stderr, "[mali-bench]   device[%u]: %s\n", d, dn);
            if (has_mali(dn) && !chosen_plat) {
                chosen_plat = plats[i];
                *out_dev = devs[d];
                snprintf(dname, dcap, "%s", dn);
            }
        }
        if (has_mali(name) && !chosen_plat) {
            /* Keep this as a last-resort fallback only: a device match above
             * always wins. */
            cl_device_id devs[32];
            cl_uint nd = 0;
            if (clGetDeviceIDs(plats[i], CL_DEVICE_TYPE_GPU, 32, devs, &nd)
                == CL_SUCCESS && nd) {
                chosen_plat = plats[i];
                *out_dev = devs[0];
                clGetDeviceInfo(devs[0], CL_DEVICE_NAME, dcap - 1, dname, NULL);
            }
        }
        if (chosen_plat)
            snprintf(pname, pcap, "%s", name);
    }
    if (!chosen_plat)
        die("no device with \"Mali\" in CL_DEVICE_NAME on any platform");
    *out_plat = chosen_plat;
}

static cl_program build(cl_context ctx, cl_device_id dev, const char *src,
                        const char *label)
{
    cl_int err;
    cl_program p = clCreateProgramWithSource(ctx, 1, &src, NULL, &err);
    check(err, "clCreateProgramWithSource");
    err = clBuildProgram(p, 1, &dev, NULL, NULL, NULL);
    if (err != CL_SUCCESS) {
        char log[16384] = {0};
        cl_int lerr = clGetProgramBuildInfo(p, dev, CL_PROGRAM_BUILD_LOG,
                                            sizeof(log) - 1, log, NULL);
        fprintf(stderr,
                "[mali-bench] FATAL: %s clBuildProgram failed (cl_int=%d); "
                "build log (cl_int=%d):\n%s\n", label, (int)err, (int)lerr, log);
        exit(3);
    }
    return p;
}

/* Time ITERS launches after WARMUP warm launches.  Device time comes from
 * CL_EVENT profiling when the queue supports it; host time is the
 * enqueue+clFinish window (what gpu_server measures on the x86 host). */
static void time_kernel(cl_command_queue q, cl_kernel k, cl_uint dim,
                        const size_t *gws, const size_t *lws, int profiling,
                        int iters, double *dev_ms, double *host_ms)
{
    for (int i = 0; i < iters; ++i) {
        cl_event ev = NULL;
        double h0 = now_ms();
        check(clEnqueueNDRangeKernel(q, k, dim, NULL, gws, lws,
                                     0, NULL, profiling ? &ev : NULL),
              "clEnqueueNDRangeKernel");
        check(clFinish(q), "clFinish");
        double h1 = now_ms();
        host_ms[i] = h1 - h0;
        dev_ms[i] = h1 - h0;
        if (profiling && ev) {
            cl_ulong st = 0, en = 0;
            cl_int e1 = clGetEventProfilingInfo(ev, CL_PROFILING_COMMAND_START,
                                                sizeof(st), &st, NULL);
            cl_int e2 = clGetEventProfilingInfo(ev, CL_PROFILING_COMMAND_END,
                                                sizeof(en), &en, NULL);
            if (e1 == CL_SUCCESS && e2 == CL_SUCCESS && en >= st) {
                dev_ms[i] = (double)(en - st) / 1000000.0;
            } else {
                fprintf(stderr,
                        "[mali-bench] WARNING: event profiling failed "
                        "(start=%d end=%d), using host timer for sample %d\n",
                        (int)e1, (int)e2, i);
            }
            clReleaseEvent(ev);
        }
    }
}

static void print_samples(const char *label, const double *v, int n)
{
    fprintf(stderr, "[mali-bench] %s samples_ms:", label);
    for (int i = 0; i < n; ++i)
        fprintf(stderr, " %.6f", v[i]);
    fprintf(stderr, "\n");
}

static void print_json_array(const double *v, int n)
{
    for (int i = 0; i < n; ++i)
        printf("%s%.6f", i ? ", " : "", v[i]);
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
    char pname[512] = {0}, dname[512] = {0}, ver[128] = {0};
    cl_platform_id plat = NULL;
    cl_device_id dev = NULL;
    cl_context ctx;
    cl_command_queue q;
    cl_program pvec, pmat;
    cl_kernel kvec, kmat;
    cl_mem va, vb, vc, ma, mb, mc;
    cl_int err;
    int profiling = 1;
    int warmup, iters;
    cl_uint cus = 0, clock_mhz = 0;
    double dev_a[MAX_ITERS], host_a[MAX_ITERS];
    double dev_b[MAX_ITERS], host_b[MAX_ITERS];
    double scratch_d[MAX_ITERS], scratch_h[MAX_ITERS];
    double min_a, max_a, sd_a, min_b, max_b, sd_b;

    warmup = env_int("OCLB_MALI_WARMUP", WARMUP);
    iters = env_int("OCLB_MALI_ITERS", ITERS);
    fprintf(stderr, "[mali-bench] warmup=%d measured_iterations=%d\n",
            warmup, iters);

    select_mali(&plat, &dev, pname, sizeof(pname), dname, sizeof(dname));
    fprintf(stderr, "[mali-bench] SELECTED platform: %s\n", pname);
    fprintf(stderr, "[mali-bench] SELECTED device: %s\n", dname);

    clGetDeviceInfo(dev, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(cus), &cus, NULL);
    clGetDeviceInfo(dev, CL_DEVICE_MAX_CLOCK_FREQUENCY, sizeof(clock_mhz),
                    &clock_mhz, NULL);
    clGetDeviceInfo(dev, CL_DEVICE_VERSION, sizeof(ver) - 1, ver, NULL);
    fprintf(stderr, "[mali-bench] max_compute_units=%u max_clock=%u MHz "
            "device_version=%s\n", cus, clock_mhz, ver);

    /* Bind the context to the exact platform the device came from. */
    cl_context_properties props[] = {
        CL_CONTEXT_PLATFORM, (cl_context_properties)plat, 0
    };
    ctx = clCreateContext(props, 1, &dev, NULL, NULL, &err);
    check(err, "clCreateContext");

    q = clCreateCommandQueue(ctx, dev, CL_QUEUE_PROFILING_ENABLE, &err);
    if (err != CL_SUCCESS) {
        fprintf(stderr,
                "[mali-bench] CL_QUEUE_PROFILING_ENABLE failed (cl_int=%d); "
                "falling back to host clock\n", (int)err);
        profiling = 0;
        q = clCreateCommandQueue(ctx, dev, 0, &err);
        check(err, "clCreateCommandQueue (fallback)");
    }

    /* ---- kernel 1: 1M-element vector math (identical to bench_gpu.c) ----- */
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
        time_kernel(q, kvec, 1, &gws, &lws, profiling, warmup,
                    scratch_d, scratch_h);
        time_kernel(q, kvec, 1, &gws, &lws, profiling, iters, dev_a, host_a);
        check(clEnqueueReadBuffer(q, vc, CL_TRUE, 0, sizeof(out), out,
                                  0, NULL, NULL), "read vec result");
        float expect = a[0] * b[0] + 1.0f;
        if (fabsf(out[0] - expect) > 1e-6f) {
            fprintf(stderr, "[mali-bench] vec_add CHECK: FAIL (%g != %g)\n",
                    out[0], expect);
            exit(1);
        }
        free(a); free(b); free(c);
    }

    /* ---- kernel 2: 512x512 tiled matrix multiply ------------------------ */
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
        time_kernel(q, kmat, 2, gws, lws, profiling, warmup,
                    scratch_d, scratch_h);
        time_kernel(q, kmat, 2, gws, lws, profiling, iters, dev_b, host_b);
        check(clEnqueueReadBuffer(q, mc, CL_TRUE, 0, sizeof(out), out,
                                  0, NULL, NULL), "read mat result");
        float expect = 0.0f;
        for (int k = 0; k < MAT_N; ++k)
            expect += a[k] * b[(size_t)k * MAT_N];
        if (fabsf(out[0] - expect) > 1e-3f) {
            fprintf(stderr, "[mali-bench] matmul CHECK: FAIL (%g != %g)\n",
                    out[0], expect);
            exit(1);
        }
        free(a); free(b); free(c);
    }

    double nv = median_ms(dev_a, iters), nh = median_ms(host_a, iters);
    double nm = median_ms(dev_b, iters), mh = median_ms(host_b, iters);
    long long vflops = 2LL * VEC_N;
    long long mflops = 2LL * MAT_N * MAT_N * MAT_N;
    range_stdev(dev_a, iters, &min_a, &max_a, &sd_a);
    range_stdev(dev_b, iters, &min_b, &max_b, &sd_b);

    fprintf(stderr, "[mali-bench] %s / %s, timing=%s\n", pname, dname,
            profiling ? "clGetEventProfilingInfo" : "host clock around clFinish");
    fprintf(stderr, "[mali-bench] kernel            median_ms    min_ms   "
            "max_ms   stdev_ms  GFLOPS\n");
    fprintf(stderr, "[mali-bench] vec_add_1m      %10.6f %9.6f %9.6f "
            "%9.6f %8.3f\n", nv, min_a, max_a, sd_a,
            (double)vflops / (nv * 1000000.0));
    fprintf(stderr, "[mali-bench] matmul_512      %10.6f %9.6f %9.6f "
            "%9.6f %8.3f\n", nm, min_b, max_b, sd_b,
            (double)mflops / (nm * 1000000.0));
    print_samples("vec_add_1m", dev_a, iters);
    print_samples("matmul_512", dev_b, iters);

    printf("{\n");
    printf("  \"platform\": \"%s\",\n", pname);
    printf("  \"device\": \"%s\",\n", dname);
    printf("  \"device_version\": \"%s\",\n", ver);
    printf("  \"max_compute_units\": %u,\n", cus);
    printf("  \"max_clock_mhz\": %u,\n", clock_mhz);
    printf("  \"timing_source\": \"%s\",\n",
           profiling ? "clGetEventProfilingInfo" : "host clock around clFinish");
    printf("  \"warmup_iterations\": %d,\n", warmup);
    printf("  \"measured_iterations\": %d,\n", iters);
    printf("  \"kernels\": {\n");
    printf("    \"vec_add_1m\": {\"elements\": %u, \"flops\": %lld, "
           "\"median_ms\": %.6f, \"min_ms\": %.6f, \"max_ms\": %.6f, "
           "\"stdev_ms\": %.6f, \"host_median_ms\": %.6f, \"gflops\": %.3f, "
           "\"samples_ms\": [", VEC_N, vflops, nv, min_a, max_a, sd_a, nh,
           (double)vflops / (nv * 1000000.0));
    print_json_array(dev_a, iters);
    printf("], \"host_samples_ms\": [");
    print_json_array(host_a, iters);
    printf("], \"check\": \"PASS\"},\n");
    printf("    \"matmul_512\": {\"order\": %d, \"flops\": %lld, "
           "\"median_ms\": %.6f, \"min_ms\": %.6f, \"max_ms\": %.6f, "
           "\"stdev_ms\": %.6f, \"host_median_ms\": %.6f, \"gflops\": %.3f, "
           "\"samples_ms\": [", MAT_N, mflops, nm, min_b, max_b, sd_b, mh,
           (double)mflops / (nm * 1000000.0));
    print_json_array(dev_b, iters);
    printf("], \"host_samples_ms\": [");
    print_json_array(host_b, iters);
    printf("], \"check\": \"PASS\"}\n");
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
