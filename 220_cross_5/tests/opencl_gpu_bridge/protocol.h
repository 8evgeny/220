/*
 * Wire protocol shared by the ARM64 OpenCL shim and the x86-64 host server.
 *
 * This file is intentionally self-contained (only stdint/stddef/stdlib/
 * string/unistd) so that it can be compiled both by the host gcc and by
 * aarch64-linux-gnu-gcc against a minimal ARM sysroot.
 *
 * Frame layout (all integers little-endian, no padding):
 *
 *   u32 magic  = 0x4F434C42 ('OCLB')
 *   u32 kind   = request opcode (guest -> host) or cl_int status (host -> guest)
 *   u32 seq    = monotonically increasing request sequence number
 *   u32 len    = number of payload bytes that follow
 *   u8  payload[len]
 *
 * Payloads are built with oclb_b_* and parsed with oclb_g_*.  All blob
 * lengths are u64, so variable-size data (kernel source, buffer contents,
 * info-query results) needs no special casing in the framing layer.
 *
 * OpenCL objects are never passed as pointers across the socket.  Both sides
 * use uint64 tokens minted by the host (OCLB_TOKEN_PREFIX | counter).  The
 * ARM side stores them in the pointer-sized opaque cl_* handle types.
 */
#ifndef GOEN220_OCL_GPU_BRIDGE_PROTOCOL_H
#define GOEN220_OCL_GPU_BRIDGE_PROTOCOL_H

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define OCLB_MAGIC          0x4F434C42u   /* 'OCLB' */
#define OCLB_WIRE_VERSION   1u
#define OCLB_ABSTRACT_NAME  "goen220_ocl_bridge_v1"
#define OCLB_FS_PATH        "/tmp/goen220_ocl_bridge.sock"
#define OCLB_TOKEN_PREFIX   0x4F4C000000000000ULL  /* 'OL' high half */
#define OCLB_MAX_PAYLOAD    (256u * 1024u * 1024u)

/* Not a Khronos error code; used when the RPC transport itself failed. */
#define OCLB_ERR_TRANSPORT  (-9999)

enum oclb_op {
    OCLB_OP_GET_PLATFORM_IDS = 1,
    OCLB_OP_GET_PLATFORM_INFO,
    OCLB_OP_GET_DEVICE_IDS,
    OCLB_OP_GET_DEVICE_INFO,
    OCLB_OP_CREATE_CONTEXT,
    OCLB_OP_CREATE_BUFFER,
    OCLB_OP_CREATE_PROGRAM_WITH_SOURCE,
    OCLB_OP_BUILD_PROGRAM,
    OCLB_OP_GET_PROGRAM_BUILD_INFO,
    OCLB_OP_CREATE_KERNEL,
    OCLB_OP_SET_KERNEL_ARG,
    OCLB_OP_CREATE_COMMAND_QUEUE,
    OCLB_OP_ENQUEUE_WRITE_BUFFER,
    OCLB_OP_ENQUEUE_READ_BUFFER,
    OCLB_OP_ENQUEUE_NDRANGE_KERNEL,
    OCLB_OP_FINISH,
    OCLB_OP_RELEASE_CONTEXT,
    OCLB_OP_RELEASE_PROGRAM,
    OCLB_OP_RELEASE_KERNEL,
    OCLB_OP_RELEASE_MEM_OBJECT,
    OCLB_OP_RELEASE_COMMAND_QUEUE,
    OCLB_OP_RELEASE_DEVICE,
    OCLB_OP_RETAIN_DEVICE
};

/* ------------------------------------------------------------------ */
/* payload builder                                                     */
/* ------------------------------------------------------------------ */
typedef struct {
    uint8_t *buf;
    size_t   len;
    size_t   cap;
    int      err;
} oclb_buf;

static inline void oclb_b_free(oclb_buf *b)
{
    free(b->buf);
    b->buf = NULL;
    b->len = b->cap = 0;
    b->err = 0;
}

static inline int oclb_b_reserve(oclb_buf *b, size_t extra)
{
    if (b->err)
        return -1;
    if (b->len + extra <= b->cap)
        return 0;
    size_t cap = b->cap ? b->cap : 256;
    while (cap < b->len + extra)
        cap *= 2;
    uint8_t *p = (uint8_t *)realloc(b->buf, cap);
    if (!p) {
        b->err = 1;
        return -1;
    }
    b->buf = p;
    b->cap = cap;
    return 0;
}

static inline void oclb_b_u32(oclb_buf *b, uint32_t v)
{
    if (oclb_b_reserve(b, 4))
        return;
    b->buf[b->len++] = (uint8_t)(v & 0xffu);
    b->buf[b->len++] = (uint8_t)((v >> 8) & 0xffu);
    b->buf[b->len++] = (uint8_t)((v >> 16) & 0xffu);
    b->buf[b->len++] = (uint8_t)((v >> 24) & 0xffu);
}

static inline void oclb_b_u64(oclb_buf *b, uint64_t v)
{
    oclb_b_u32(b, (uint32_t)(v & 0xffffffffu));
    oclb_b_u32(b, (uint32_t)(v >> 32));
}

/* length-prefixed byte blob */
static inline void oclb_b_blob(oclb_buf *b, const void *data, uint64_t n)
{
    oclb_b_u64(b, n);
    if (oclb_b_reserve(b, (size_t)n))
        return;
    if (n)
        memcpy(b->buf + b->len, data, (size_t)n);
    b->len += (size_t)n;
}

static inline void oclb_b_str(oclb_buf *b, const char *s)
{
    oclb_b_blob(b, s, s ? (uint64_t)strlen(s) : 0);
}

/* ------------------------------------------------------------------ */
/* payload cursor                                                      */
/* ------------------------------------------------------------------ */
typedef struct {
    const uint8_t *p;
    const uint8_t *end;
    int            err;
} oclb_cur;

static inline void oclb_c_init(oclb_cur *c, const uint8_t *buf, size_t len)
{
    c->p = buf;
    c->end = buf ? buf + len : buf;
    c->err = 0;
}

static inline uint32_t oclb_g_u32(oclb_cur *c)
{
    if (!c->p || (size_t)(c->end - c->p) < 4) {
        c->err = 1;
        return 0;
    }
    uint32_t v = (uint32_t)c->p[0] |
                 ((uint32_t)c->p[1] << 8) |
                 ((uint32_t)c->p[2] << 16) |
                 ((uint32_t)c->p[3] << 24);
    c->p += 4;
    return v;
}

static inline uint64_t oclb_g_u64(oclb_cur *c)
{
    uint64_t lo = oclb_g_u32(c);
    uint64_t hi = oclb_g_u32(c);
    return lo | (hi << 32);
}

static inline const uint8_t *oclb_g_blob(oclb_cur *c, uint64_t *n)
{
    uint64_t len = oclb_g_u64(c);
    if (n)
        *n = len;
    if (c->err || len > (uint64_t)(c->end - c->p)) {
        c->err = 1;
        return NULL;
    }
    const uint8_t *p = c->p;
    c->p += (size_t)len;
    return p;
}

/* ------------------------------------------------------------------ */
/* socket framing                                                      */
/* ------------------------------------------------------------------ */
static inline int oclb_write_all(int fd, const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    while (n) {
        ssize_t w = write(fd, p, n);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (w == 0)
            return -1;
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

static inline int oclb_read_all(int fd, void *data, size_t n)
{
    uint8_t *p = (uint8_t *)data;
    while (n) {
        ssize_t r = read(fd, p, n);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (r == 0)
            return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

static inline int oclb_send_frame(int fd, uint32_t kind, uint32_t seq,
                                  const oclb_buf *payload)
{
    if (payload->err)
        return -1;
    if (payload->len > OCLB_MAX_PAYLOAD)
        return -1;
    uint8_t hdr[16];
    oclb_buf t = {0};
    t.buf = hdr;
    t.cap = sizeof(hdr);
    oclb_b_u32(&t, OCLB_MAGIC);
    oclb_b_u32(&t, kind);
    oclb_b_u32(&t, seq);
    oclb_b_u32(&t, (uint32_t)payload->len);
    if (oclb_write_all(fd, hdr, sizeof(hdr)))
        return -1;
    if (payload->len && oclb_write_all(fd, payload->buf, payload->len))
        return -1;
    return 0;
}

/* Returns 0 and fills *kind (opcode for request, cl_int status for reply)
 * and *out.  Caller owns out->buf. */
static inline int oclb_recv_frame(int fd, uint32_t *kind, uint32_t *seq,
                                  oclb_buf *out)
{
    uint8_t hdr[16];
    if (oclb_read_all(fd, hdr, sizeof(hdr)))
        return -1;
    oclb_cur c;
    oclb_c_init(&c, hdr, sizeof(hdr));
    uint32_t magic = oclb_g_u32(&c);
    uint32_t k = oclb_g_u32(&c);
    uint32_t s = oclb_g_u32(&c);
    uint32_t n = oclb_g_u32(&c);
    if (c.err || magic != OCLB_MAGIC || n > OCLB_MAX_PAYLOAD)
        return -1;
    memset(out, 0, sizeof(*out));
    if (n) {
        out->buf = (uint8_t *)malloc(n);
        if (!out->buf)
            return -1;
        if (oclb_read_all(fd, out->buf, n)) {
            oclb_b_free(out);
            return -1;
        }
        out->len = out->cap = n;
    }
    *kind = k;
    *seq = s;
    return 0;
}

#endif /* GOEN220_OCL_GPU_BRIDGE_PROTOCOL_H */
