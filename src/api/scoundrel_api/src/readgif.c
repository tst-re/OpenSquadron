/**
 * @file readgif.c
 * @brief scoundrel_api readgif group: the ported READGIF GIF decoder behind a flat C ABI.
 *
 * READGIF needs two LecShare services to run: MEMORY.workspace (the LZW work buffer + handle allocation) and FILE.io
 * (reading the GIF stream). This file brings up a minimal registry backed by malloc and stdio, wires READGIF's
 * service-slot globals and runs its Init + Startup once on first use. It then drives the real open -> decode-frame ->
 * close chain and converts the decoded 8-bit indexed frame into a freshly allocated BGRA buffer (B,G,R,A byte order).
 * Nothing is reimplemented: only services are supplied and buffers are marshalled. Pixel buffers are released through
 * scoundrel_readgif_Free. Ported 1:1 from the obsolete readgif_wrapper.c (entry points renamed, ping dropped).
 * Declarations: scoundrel_api_readgif.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>

#include "scoundrel_api.h"
#include "readgif/readgif.h"     /* the GIF reader public API */
#include "insane/memory.h"       /* struct memory_buffers_vtable */
#include "insane/stdfile.h"      /* struct stdfile_file_vtable */
#include "lecshare/types.h"      /* struct lec_share */

#define RG_API SCOUNDREL_API_EXPORT

/* Result codes (mirrored on the C# side). */
#define RG_OK          0
#define RG_ERR_INIT  (-1)
#define RG_ERR_OPEN  (-2)
#define RG_ERR_DECODE (-3)
#define RG_ERR_ARG   (-4)

/* ================================================================== */
/*  MEMORY.workspace service (malloc / free / realloc).                */
/*                                                                      */
/*  GetFrame decodes the frame's 8-bit indices into a work buffer of     */
/*  imageWidth*imageHeight bytes that it allocates here. Given a         */
/*  destination bitmap it then copies that buffer into bitmap->pixels    */
/*  with bitmap_CopyRect (destination = first argument) at the image's   */
/*  (left, top), clipped to the bitmap size only, and frees the buffer.  */
/*  The wrapper wants the image at its own size without a destination    */
/*  bitmap, so it decodes with a NULL bitmap (no copy) and captures the  */
/*  work buffer the moment GetFrame frees it. The 432-byte handle        */
/*  allocation is excluded; the only other allocation is the index      */
/*  buffer.                                                              */
/* ================================================================== */

#define RG_HANDLE_SIZE 432

static unsigned char *g_work_ptr;        /* last non-handle allocation */
static int            g_work_size;       /* its size in bytes */
static unsigned char *g_decoded;         /* snapshot of the freed work buffer */
static int            g_decoded_size;

static void *__cdecl mem_alloc(int size, const char *f, int l) {
    void *p;
    (void)f; (void)l;
    p = calloc(1, (size_t)(size > 0 ? size : 1));
    if (size != RG_HANDLE_SIZE) {
        g_work_ptr = (unsigned char *)p;
        g_work_size = size;
    }
    return p;
}
static void __cdecl mem_free(void *p, const char *f, int l) {
    (void)f; (void)l;
    if (p && p == g_work_ptr && g_work_size > 0) {
        free(g_decoded);
        g_decoded = (unsigned char *)malloc((size_t)g_work_size);
        if (g_decoded) {
            memcpy(g_decoded, p, (size_t)g_work_size);
            g_decoded_size = g_work_size;
        }
        g_work_ptr = NULL;
    }
    free(p);
}
static void *__cdecl mem_realloc(void *p, int size, const char *f, int l) { (void)f; (void)l; return realloc(p, (size_t)size); }
static struct memory_buffers_vtable g_mem_vtable = { &mem_alloc, &mem_free, &mem_realloc };

/* ================================================================== */
/*  FILE.io service over real files (per-handle cursor, fopen-backed).  */
/* ================================================================== */

static void *__cdecl file_open(const char *path, const char *mode) {
    return (void *)fopen(path, mode && mode[0] ? mode : "rb");
}
static int __cdecl file_close(void *h) {
    if (h) fclose((FILE *)h);
    return 0;
}
static int __cdecl file_read(void *h, void *buf, int size) {
    if (!h || size <= 0) return 0;
    return (int)fread(buf, 1, (size_t)size, (FILE *)h);
}
static int __cdecl file_write(void *h, void *data, unsigned int size) {
    if (!h || !size) return 0;
    return (int)fwrite(data, 1, (size_t)size, (FILE *)h);
}
static int __cdecl file_tell(void *h) {
    return h ? (int)ftell((FILE *)h) : 0;
}
static int __cdecl file_seek(void *h, int offset, int origin) {
    /* origin 0=SET, 1=CUR, 2=END (matches SEEK_* on Win32). */
    if (!h) return 0;
    fseek((FILE *)h, offset, origin == 0 ? SEEK_SET : origin == 1 ? SEEK_CUR : SEEK_END);
    return (int)ftell((FILE *)h);
}
static int __cdecl file_getsize(void *h) {
    long cur, end;
    if (!h) return 0;
    cur = ftell((FILE *)h);
    fseek((FILE *)h, 0, SEEK_END);
    end = ftell((FILE *)h);
    fseek((FILE *)h, cur, SEEK_SET);
    return (int)end;
}
static int __cdecl file_readline(void *h, char *buf, int maxLen) {
    int n = 0, c;
    if (!h || maxLen <= 0) return 0;
    while (n < maxLen - 1 && (c = fgetc((FILE *)h)) != EOF) {
        buf[n++] = (char)c;
        if (c == '\n') break;
    }
    buf[n] = 0;
    return n ? (int)(intptr_t)buf : 0;
}
static int __cdecl file_eof(void *h) {
    return h ? feof((FILE *)h) : 1;
}
static int file_printf(void *h, char *fmt, ...) { (void)h; (void)fmt; return 0; }
static int __cdecl file_getchar(void *h) {
    return h ? fgetc((FILE *)h) : -1;
}
static int __cdecl file_putchar(void *h, unsigned char ch) {
    return h ? fputc(ch, (FILE *)h) : -1;
}

static struct stdfile_file_vtable g_file_vtable = {
    &file_open, &file_close, &file_read, &file_write,
    &file_tell, &file_seek, &file_getsize, &file_getsize,
    &file_readline, &file_eof, &file_printf,
    &file_getchar, &file_putchar,
};

/* ================================================================== */
/*  Minimal LecShare registry: resolves MEMORY.workspace + FILE.io.    */
/* ================================================================== */

static int __cdecl reg_register(char *name, void *func) { (void)name; (void)func; return 0; }
static int __cdecl reg_unregister(const char *name) { (void)name; return 0; }
static void *__cdecl reg_getservice(const char *serviceName, const char *fallbackConfig) {
    (void)fallbackConfig;
    if (serviceName && strcmp(serviceName, "MEMORY.workspace") == 0) return &g_mem_vtable;
    if (serviceName && strcmp(serviceName, "FILE.io") == 0)          return &g_file_vtable;
    return NULL;
}
static int __cdecl reg_release(void *func) { (void)func; return 0; }
static char *__cdecl reg_findservice(const char *typeName, int index) { (void)typeName; (void)index; return NULL; }
static int __cdecl reg_getobjcount(const char *typeName) { (void)typeName; return 0; }
static int reg_printf(const char *fmt, ...) { (void)fmt; return 0; }

static struct lec_share g_share;

/* ================================================================== */
/*  One-time bring-up.                                                 */
/* ================================================================== */

static int g_initialised;

/* The service slots of the readgif library are globals that the media group of scoundrel_api also writes (with its own
 * services); every use of this group re-applies its own, see media.c rewire_services. */
static void wire_slots(void) {
    readgif_Share_6C53E0 = &g_share;
    readgif_Config_6C53E4 = NULL;
    readgif_MemoryService_6C53D8 = &g_mem_vtable;
    readgif_FileService_6C53DC = &g_file_vtable;
}

static int ensure_init(void) {
    int param = 0;
    if (g_initialised) {
        wire_slots();
        return RG_OK;
    }

    memset(&g_share, 0, sizeof(g_share));
    g_share.RegisterService_50BB16       = &reg_register;
    g_share.UnregisterService_50BBDE     = &reg_unregister;
    g_share.GetService_50BC78            = &reg_getservice;
    g_share.ReleaseService_50BDBD        = &reg_release;
    g_share.FindService_50BFB8           = &reg_findservice;
    g_share.GetObjectsOfTypeCount_50C1B2 = &reg_getobjcount;
    g_share.Printf_50C66C                = &reg_printf;

    wire_slots();

    if (readgif_Init_5392F0(&g_share, &param) != 0 || readgif_Startup_539357() != 0)
        return RG_ERR_INIT;

    g_initialised = 1;
    return RG_OK;
}

/* ================================================================== */
/*  Public C ABI.                                                      */
/* ================================================================== */

/** Tests a path by .gif extension or GIF87a/GIF89a magic. Returns 1/0. */
RG_API int scoundrel_readgif_CanRead(const char *path) {
    if (!path) return 0;
    if (ensure_init() != RG_OK) return 0;
    return readgif_CanRead_5394BD((char *)path, 1);
}

/**
 * Decode the first frame of @p path into a freshly allocated BGRA buffer.
 *
 * On success *outBgra holds width*height ARGB32 pixels (B,G,R,A byte order),
 * *outW / *outH the logical screen dimensions, and *outFrames the sequenced
 * frame count. Release *outBgra with scoundrel_readgif_Free. Returns RG_OK or a
 * negative RG_ERR_* code.
 */
RG_API int scoundrel_readgif_Decode(const char *path, uint32_t **outBgra,
                                  int *outW, int *outH, int *outFrames) {
    struct readgif_handle *handle = NULL;
    uint32_t palette[256];
    uint32_t *out;
    unsigned char *ob;
    int w = 0, h = 0, dur = 0, flags = 0, frames = 0, iw, ih, n, i, rc;

    if (!path || !outBgra || !outW || !outH) return RG_ERR_ARG;
    *outBgra = NULL; *outW = 0; *outH = 0;
    if (outFrames) *outFrames = 0;
    if (ensure_init() != RG_OK) return RG_ERR_INIT;

    if (readgif_Open_539582(&handle, (char *)path) != 0 || !handle)
        return RG_ERR_OPEN;

    readgif_GetFrameInfo_53976F(handle, &w, &h, &dur, &flags, &frames);

    /* Reset the work-buffer capture and decode with a NULL destination bitmap so
       the decoded indices stay in the work buffer; mem_free snapshots them. The
       palette is filled from the GIF color table. */
    free(g_decoded);
    g_decoded = NULL; g_decoded_size = 0;
    g_work_ptr = NULL; g_work_size = 0;
    memset(palette, 0, sizeof(palette));

    rc = readgif_GetFrame_5397DE(handle, NULL, (struct hal_color_rgba *)palette);
    iw = handle->imageDesc.width;
    ih = handle->imageDesc.height;
    readgif_Close_539709(&handle);

    if (rc != 0 || !g_decoded || iw <= 0 || ih <= 0 ||
        iw > 16384 || ih > 16384 || g_decoded_size < iw * ih) {
        free(g_decoded); g_decoded = NULL; g_decoded_size = 0;
        return RG_ERR_DECODE;
    }

    n = iw * ih;
    out = (uint32_t *)malloc((size_t)n * 4);
    if (!out) {
        free(g_decoded); g_decoded = NULL; g_decoded_size = 0;
        return RG_ERR_DECODE;
    }

    /* Indexed -> BGRA. palette entries are stored R,G,B,A in memory. */
    ob = (unsigned char *)out;
    for (i = 0; i < n; ++i) {
        const unsigned char *src = (const unsigned char *)&palette[g_decoded[i]];
        ob[i * 4 + 0] = src[2];   /* B */
        ob[i * 4 + 1] = src[1];   /* G */
        ob[i * 4 + 2] = src[0];   /* R */
        ob[i * 4 + 3] = 0xFF;     /* A */
    }

    free(g_decoded); g_decoded = NULL; g_decoded_size = 0;
    *outBgra = out;
    *outW = iw;
    *outH = ih;
    if (outFrames) *outFrames = frames;
    return RG_OK;
}

/** Release a buffer returned by scoundrel_readgif_Decode. */
RG_API void scoundrel_readgif_Free(uint32_t *buf) {
    free(buf);
}
