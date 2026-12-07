/*
 * Minimal ARM64 smoke test for the OpenCL GPU bridge.
 *
 * It only calls clGetPlatformIDs / clGetPlatformInfo (and optionally device
 * queries).  With the PoCL ICD the name is "PoCL"; with the bridge it MUST be
 * "NVIDIA CUDA", which proves the shim intercepts calls under qemu-user and
 * that the host server reaches the GPU.  The tracker .so is not involved.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <string.h>

typedef int32_t cl_int;
typedef uint32_t cl_uint;
typedef cl_uint cl_platform_info;
typedef cl_uint cl_device_info;
typedef cl_uint cl_device_type;
typedef struct _cl_platform_id *cl_platform_id;
typedef struct _cl_device_id *cl_device_id;

extern cl_int clGetPlatformIDs(cl_uint, cl_platform_id *, cl_uint *);
extern cl_int clGetPlatformInfo(cl_platform_id, cl_platform_info, size_t,
                                void *, size_t *);
extern cl_int clGetDeviceIDs(cl_platform_id, cl_device_type, cl_uint,
                             cl_device_id *, cl_uint *);
extern cl_int clGetDeviceInfo(cl_device_id, cl_device_info, size_t,
                              void *, size_t *);

#define CL_PLATFORM_NAME 0x0902
#define CL_DEVICE_NAME   0x102b
#define CL_DEVICE_TYPE_GPU (1u << 2)

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

int main(void)
{
    double t0 = now_ms();
    cl_uint n = 0;
    cl_int err = clGetPlatformIDs(0, NULL, &n);
    if (err != 0 || n == 0) {
        printf("FAIL: clGetPlatformIDs size query -> err=%d n=%u\n", err, n);
        return 1;
    }
    cl_platform_id plats[8];
    err = clGetPlatformIDs(8, plats, NULL);
    if (err != 0) {
        printf("FAIL: clGetPlatformIDs data query -> err=%d\n", err);
        return 1;
    }
    char name[256] = {0};
    size_t got = 0;
    err = clGetPlatformInfo(plats[0], CL_PLATFORM_NAME, sizeof(name) - 1,
                            name, &got);
    if (err != 0) {
        printf("FAIL: clGetPlatformInfo -> err=%d\n", err);
        return 1;
    }
    printf("PLATFORM[%u/%u]: %s (size_ret=%zu)\n", n, 1u, name, got);

    /* Extra evidence: device enumeration also goes through the bridge. */
    cl_uint nd = 0;
    err = clGetDeviceIDs(plats[0], CL_DEVICE_TYPE_GPU, 0, NULL, &nd);
    if (err == 0 && nd) {
        cl_device_id devs[8];
        if (clGetDeviceIDs(plats[0], CL_DEVICE_TYPE_GPU, 8, devs, NULL) == 0) {
            char dname[256] = {0};
            if (clGetDeviceInfo(devs[0], CL_DEVICE_NAME, sizeof(dname) - 1,
                                dname, NULL) == 0)
                printf("DEVICE[%u]: %s\n", nd, dname);
        }
    } else {
        printf("DEVICE query: err=%d n=%u (non-fatal)\n", err, nd);
    }

    double t1 = now_ms();
    printf("ELAPSED: %.3f ms\n", t1 - t0);
    if (strstr(name, "NVIDIA CUDA"))
        printf("RESULT: PASS (bridge reached NVIDIA CUDA)\n");
    else
        printf("RESULT: NOT NVIDIA (this is the PoCL/other path)\n");
    return 0;
}
