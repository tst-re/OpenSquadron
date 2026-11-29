/**
 * @file media.c
 * @brief scoundrel_api media group: still-image decode (BM, TGA, GIF, FLIC, PCX, ILBM, JPEG through the READANIM meta-reader)
 *        and SANM animation frame decode to BGRA buffers.
 *
 * Ported from the obsolete media_bridge.c (entry points renamed mb_* -> scoundrel_media_*; every export re-applies this
 * group's reader service slots first, see rewire_services). Output buffers are malloc'd by the group and released with
 * scoundrel_media_Free. Single-instance, not thread-safe. Declarations: scoundrel_api_media.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <excpt.h>     /* __try/__except (SEH) to survive in-progress delta kernels */

#include "scoundrel_api.h"
#include "readauto/readauto.h"      /* the READANIM meta-reader */
#include "readbm/readbm.h"          /* Std-BM reader */
#include "readtga/readtga.h"        /* TGA reader */
#include "readgif/readgif.h"        /* GIF reader */
#include "readflic/readflic.h"      /* FLIC reader */
#include "readpcx/readpcx.h"        /* PCX reader */
#include "readilbm/readilbm.h"      /* ILBM reader */
#include "readjpeg/readjpeg.h"      /* JPEG reader */
#include "animframe/animframe.h"    /* SANM frame-decode service + generic flobdec_vtable */
#include "blocky16/blocky16.h"      /* blocky16 FLOBDEC video codec */
#include "insane/bitmap.h"          /* struct insane_bitmap + real bitmap module */
#include "insane/memory.h"          /* struct memory_buffers_vtable */
#include "insane/stdfile.h"         /* struct stdfile_file_vtable */
#include "lecshare/lecshare.h"      /* struct lec_share */

#define MB_API SCOUNDREL_API_EXPORT

/* Decode result codes (also surfaced to C#). winuser.h (reached through
   insane/services.h) defines MB_OK as a MessageBox flag; the bridge's own
   meaning replaces it in this TU. */
#ifdef MB_OK
#undef MB_OK
#endif
#define MB_OK            0
#define MB_ERR_INIT     (-1)
#define MB_ERR_OPEN     (-2)
#define MB_ERR_DECODE   (-3)
#define MB_ERR_ARG      (-4)
#define MB_ERR_DELTA    (-5)   /* SANM motion-delta frame -- skipped (not a keyframe) */

/* ================================================================== */
/*  MEMORY.workspace service (malloc / free / realloc).                */
/* ================================================================== */

static void *__cdecl mem_alloc(int size, const char *f, int l)            { (void)f; (void)l; return calloc(1, (size_t)size); }
static void  __cdecl mem_free(void *p, const char *f, int l)              { (void)f; (void)l; free(p); }
static void *__cdecl mem_realloc(void *p, int size, const char *f, int l) { (void)f; (void)l; return realloc(p, (size_t)size); }
static struct memory_buffers_vtable g_mem_vtable = { &mem_alloc, &mem_free, &mem_realloc };

/* ================================================================== */
/*  FILE.io service over real files (per-handle cursor, fopen-backed).  */
/*                                                                      */
/*  readauto's CanRead magic probe opens+reads+closes, then the bound   */
/*  reader Opens again for the header, then GetFrame seeks the trailing  */
/*  palette -- each open needs an independent cursor, which a real FILE* */
/*  provides naturally.                                                  */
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
/*  BITMAP.workspace service for the still-image readers.              */
/*                                                                      */
/*  readbm/readtga/... GetFrame Creates a temp bitmap, decodes into it, */
/*  then calls bitmap_BlitUp(flags, callerBitmap, ..., tempBitmap, 0)   */
/*  -- caller is the SOURCE, temp is the DESTINATION (the documented     */
/*  BlitUp direction quirk). The readers Create with a FORMAT CODE       */
/*  (0/2/4/6 ...) that encodes colorModel + bpp + the RGB/BGR channel    */
/*  layout, so we forward Create/CreateEx to the REAL engine bitmap      */
/*  service (which builds the correct descriptor + channel shifts that   */
/*  ConvertToARGB32 later needs) and capture the temp. We then MIRROR    */
/*  the temp's descriptor into the caller frame and alias its pixels at  */
/*  the temp's buffer: at BlitUp time caller == temp exactly, so the     */
/*  equal-format CopyRect memcpy's the buffer onto itself -- a no-op --  */
/*  and the decoded pixels stay in the temp. Free is a no-op so the temp */
/*  survives GetFrame; scoundrel_media_DecodeImage releases it after converting.     */
/* ================================================================== */

/* The readers split into three blit shapes (see scoundrel_media_DecodeImage):
 *   - readbm / readjpeg call BlitUp(caller -> temp), leaving the decode in the
 *     temp, so the caller frame must ALIAS the temp's buffer (the BlitUp then
 *     self-copies = no-op) -> g_img_alias = 1.
 *   - readtga Creates a temp then Blit(temp -> caller), so the caller needs its
 *     OWN buffer (g_img_sep) distinct from the temp -> g_img_alias = 0.
 *   - readgif/flic/pcx/ilbm decode 8bpp indices straight into the caller's
 *     buffer and never Create a temp -> caller is pre-set to g_img_sep.
 * Either way the decoded pixels end up addressable through g_img_caller. */
static struct insane_bitmap *g_img_caller;   /* the caller frame the readers fill */
static struct insane_bitmap *g_img_temp;     /* the real temp a reader Created (to free) */
static unsigned char        *g_img_sep;      /* the caller's own buffer (non-alias mode) */
static int                   g_img_alias;    /* 1 = caller shares the temp's buffer */

static void mirror_into_caller(struct insane_bitmap *temp) {
    g_img_temp = temp;
    if (g_img_caller) {
        *g_img_caller = *temp;               /* adopt the reader's pixel format */
        g_img_caller->pixels = g_img_alias ? temp->pixels : (void *)g_img_sep;
    }
}

static int __cdecl imgbm_create(struct insane_bitmap **out, int w, int h, enum bitmap_pixel_format format) {
    int rc = bitmap_Create_50D2C7(out, w, h, format);
    if (rc || !*out) return rc ? rc : -1;
    mirror_into_caller(*out);
    return 0;
}
static int __cdecl imgbm_createex(struct insane_bitmap **out, int w, int h,
                                  int colorModel, int bytesPerPixel, int bitsPerPixel,
                                  const struct insane_bitmap_format *fd) {
    int rc = bitmap_CreateEx_50D91D(out, w, h, colorModel, bytesPerPixel, bitsPerPixel, fd);
    if (rc || !*out) return rc ? rc : -1;
    mirror_into_caller(*out);
    return 0;
}
static int __cdecl imgbm_free(struct insane_bitmap **h) {
    /* No-op: keep the temp alive so scoundrel_media_DecodeImage can read + convert it. */
    (void)h;
    return 0;
}
static struct insane_bitmap_vtable g_imgbm_vtable = { &imgbm_create, &imgbm_createex, &imgbm_free };

/* ================================================================== */
/*  blocky16 generic-flobdec adapter (SANM video path).                */
/*  Identical mapping to sanmsmoke.c: ANIMFRAME drives the GENERIC      */
/*  6-slot flobdec_vtable; blocky16 exposes an 8-slot vtable, so the    */
/*  adapter forwards each generic slot onto blocky16's real functions.  */
/* ================================================================== */

static int __cdecl sanm_blit_callback(int dst, int a3, int a4, int a5,
                                      int src, int params, int colorLut) {
    /* blocky16 hands us its real decoded internal bitmap directly; copy its
       pixels into our dst (the aliasing quirk again -- see sanmsmoke.c). */
    struct insane_bitmap *s = (struct insane_bitmap *)(intptr_t)src;
    struct insane_bitmap *d = (struct insane_bitmap *)(intptr_t)dst;
    int rows, copyBytes, y;
    (void)a3; (void)a4; (void)a5; (void)params; (void)colorLut;
    if (!s || !d || !s->pixels || !d->pixels) return 0;
    rows = s->height < d->height ? s->height : d->height;
    copyBytes = s->stride < d->stride ? s->stride : d->stride;
    for (y = 0; y < rows; ++y)
        memcpy((char *)d->pixels + y * d->stride,
               (char *)s->pixels + y * s->stride, (size_t)copyBytes);
    return 1;
}

static void *__cdecl adapt_init(void) { return NULL; }
static int   __cdecl adapt_getinfo1(void) { return blocky16_GetCodecId_52C79B(); }
static int   __cdecl adapt_getinfo2(void) { return 0; }
static void  __cdecl adapt_reset(void)    { blocky16_Reset_52C7AC(); }
static void  __cdecl adapt_loaddata(void *data, int size) { (void)data; (void)size; }

static char __cdecl adapt_decodeblock(int dst, int x, int y, int p, char *pal,
                                      void *data, int size, int flags, int p1, int p2) {
    struct blocky16_frame_header *hdr = (struct blocky16_frame_header *)data;
    int16_t setup[4];
    (void)p; (void)pal; (void)size; (void)p1; (void)p2;
    /* Setup (re)allocs the decode state for the frame dims; only do it on a
       keyframe (codecType 0). Motion-delta blocks reuse the state Setup left so
       they can reference the previously decoded frame. */
    if (hdr->codecType == 0) {
        setup[0] = 0;
        setup[1] = hdr->width;
        setup[2] = hdr->height;
        setup[3] = hdr->pixelFormat ? hdr->pixelFormat : 8;
        blocky16_Setup_52C7B6(setup);
    }
    return (char)blocky16_Decode_52CA81((struct insane_bitmap *)(intptr_t)dst,
                                        NULL, x, y, NULL,
                                        hdr, 0, (char)flags);
}

static struct flobdec_vtable g_codec_adapter = {
    &adapt_init, &adapt_getinfo1, &adapt_getinfo2,
    &adapt_reset, &adapt_loaddata, &adapt_decodeblock,
};

/* ================================================================== */
/*  The LecShare registry.                                             */
/*                                                                      */
/*  Tracks READANIM sub-readers (for readauto's enumeration) AND the    */
/*  FLOBDEC codec count (for animframe's enumeration). Resolves every   */
/*  service the brought-up modules ask for by name.                     */
/* ================================================================== */

#define MAX_READANIM 12
static struct insane_readanim_vtable *g_readanim_objs[MAX_READANIM];
static int                            g_readanim_count;
static int                            g_flobdec_count;

static int __cdecl reg_register(char *name, void *func) {
    if (name && strncmp(name, "READANIM=", 9) == 0 && g_readanim_count < MAX_READANIM)
        g_readanim_objs[g_readanim_count++] = (struct insane_readanim_vtable *)func;
    else if (name && strncmp(name, "FLOBDEC=", 8) == 0)
        ++g_flobdec_count;
    return 0;
}
static int __cdecl reg_unregister(const char *name) { (void)name; return 0; }

static void *__cdecl reg_getservice(const char *serviceName, const char *fallbackConfig) {
    if (strcmp(serviceName, "MEMORY.workspace") == 0) return &g_mem_vtable;
    if (strcmp(serviceName, "FILE.io") == 0)          return &g_file_vtable;
    /* Still-image readers acquire BITMAP.work (readtga/readjpeg) or
       BITMAP.workspace (readbm) -> our temp-capturing wrapper service. */
    if (strncmp(serviceName, "BITMAP.work", 11) == 0) return &g_imgbm_vtable;
    /* blocky16 (BITMAP.clear) + animframe (BITMAP.buffers) want REAL bitmaps. */
    if (strncmp(serviceName, "BITMAP", 6) == 0)       return &bitmap_BitmapVtable_632AD0;
    /* READANIM.chainto: readauto resolves the k-th sub-reader's vtable; the
       FindService token encodes (index + 1) in fallbackConfig. */
    if (strcmp(serviceName, "READANIM.chainto") == 0) {
        int idx = (int)(intptr_t)fallbackConfig - 1;
        if (idx >= 0 && idx < g_readanim_count) return g_readanim_objs[idx];
        return NULL;
    }
    /* FLOBDEC.temp: animframe asks for the k-th codec's vtable -> the adapter. */
    if (strcmp(serviceName, "FLOBDEC.temp") == 0) {
        int idx = (int)(intptr_t)fallbackConfig - 1;
        if (idx >= 0 && idx < g_flobdec_count) return &g_codec_adapter;
        return NULL;
    }
    return NULL;   /* VIDEO.* / VIRTHERC.debug / SOUND.* are optional. */
}
static int __cdecl reg_release(void *func) { (void)func; return 0; }

static char *__cdecl reg_findservice(const char *typeName, int index) {
    /* Returns a non-NULL token encoding (index + 1) for both READANIM + FLOBDEC. */
    int count = 0;
    if (typeName && strcmp(typeName, "READANIM") == 0) count = g_readanim_count;
    else if (typeName && strcmp(typeName, "FLOBDEC") == 0) count = g_flobdec_count;
    if (index < 0 || index >= count) return NULL;
    return (char *)(intptr_t)(index + 1);
}
static int __cdecl reg_getobjcount(const char *typeName) {
    if (typeName && strcmp(typeName, "READANIM") == 0) return g_readanim_count;
    if (typeName && strcmp(typeName, "FLOBDEC") == 0)   return g_flobdec_count;
    return 0;
}
static int reg_printf(const char *fmt, ...) { (void)fmt; return 0; }

static struct lec_share g_share;

static void wire_share(void) {
    memset(&g_share, 0, sizeof(g_share));
    g_share.RegisterService_50BB16       = &reg_register;
    g_share.UnregisterService_50BBDE     = &reg_unregister;
    g_share.GetService_50BC78            = &reg_getservice;
    g_share.ReleaseService_50BDBD        = &reg_release;
    g_share.FindService_50BFB8           = &reg_findservice;
    g_share.GetObjectsOfTypeCount_50C1B2 = &reg_getobjcount;
    g_share.Printf_50C66C                = &reg_printf;
}

/* ================================================================== */
/*  Module bring-up helpers.                                           */
/* ================================================================== */

/* The reader libraries keep their service slots in globals that the readgif group of scoundrel_api (and any other user of
 * these libraries) also writes with ITS OWN services. Every export of this group re-applies its own slots first, so the two
 * groups can be used in one process. */
static void rewire_services(void) {
    readbm_Share_6C53CC = &g_share;
    readbm_Config_6C53D0 = NULL;
    readbm_MemoryService_6C53C0 = &g_mem_vtable;
    readbm_FileService_6C53C4 = &g_file_vtable;
    readbm_BitmapService_6C53C8 = &g_imgbm_vtable;
    readtga_Share_6C53B4 = &g_share;
    readtga_Config_6C53B8 = NULL;
    readtga_MemoryService_6C53A8 = &g_mem_vtable;
    readtga_FileService_6C53AC = &g_file_vtable;
    readtga_BitmapService_6C53B0 = &g_imgbm_vtable;
    readgif_Share_6C53E0 = &g_share;
    readgif_Config_6C53E4 = NULL;
    readgif_MemoryService_6C53D8 = &g_mem_vtable;
    readgif_FileService_6C53DC = &g_file_vtable;
    readflic_Share_6C5408 = &g_share;
    readflic_Config_6C540C = NULL;
    readflic_MemoryService_6C5400 = &g_mem_vtable;
    readflic_FileService_6C5404 = &g_file_vtable;
    readpcx_Share_6C53F4 = &g_share;
    readpcx_Config_6C53F8 = NULL;
    readpcx_MemoryService_6C53EC = &g_mem_vtable;
    readpcx_FileService_6C53F0 = &g_file_vtable;
    readilbm_Share_6C5420 = &g_share;
    readilbm_Config_6C5BF8 = NULL;
    readilbm_MemoryService_6C5418 = &g_mem_vtable;
    readilbm_FileService_6C541C = &g_file_vtable;
    readjpeg_Share_6C539C = &g_share;
    readjpeg_Config_6C53A0 = NULL;
    readjpeg_MemoryService_6C52C8 = &g_mem_vtable;
    readjpeg_FileService_6C5394 = &g_file_vtable;
    readjpeg_BitmapService_6C5398 = &g_imgbm_vtable;
    readauto_Share_6C5C08 = &g_share;
    readauto_Config_6C5C0C = NULL;
    readauto_MemoryService_6C5C00 = &g_mem_vtable;
    readauto_FileService_6C5C04 = &g_file_vtable;
}

static int g_initialised;

MB_API int scoundrel_media_Init(void) {
    int param = 0;
    if (g_initialised) return MB_OK;

    wire_share();

    /* ---- Still-image readers (each registers READANIM=insane_<fmt>). ---- */
    readbm_Share_6C53CC = &g_share; readbm_Config_6C53D0 = NULL;
    readbm_MemoryService_6C53C0 = &g_mem_vtable; readbm_FileService_6C53C4 = &g_file_vtable;
    readbm_BitmapService_6C53C8 = &g_imgbm_vtable;
    if (readbm_Init_5381F0(&g_share, &param) || readbm_Startup_538257()) return MB_ERR_INIT;

    readtga_Share_6C53B4 = &g_share; readtga_Config_6C53B8 = NULL;
    readtga_MemoryService_6C53A8 = &g_mem_vtable; readtga_FileService_6C53AC = &g_file_vtable;
    readtga_BitmapService_6C53B0 = &g_imgbm_vtable;
    if (readtga_Init_5374B0(&g_share, &param) || readtga_Startup_537517()) return MB_ERR_INIT;

    readgif_Share_6C53E0 = &g_share; readgif_Config_6C53E4 = NULL;
    readgif_MemoryService_6C53D8 = &g_mem_vtable; readgif_FileService_6C53DC = &g_file_vtable;
    if (readgif_Init_5392F0(&g_share, &param) || readgif_Startup_539357()) return MB_ERR_INIT;

    readflic_Share_6C5408 = &g_share; readflic_Config_6C540C = NULL;
    readflic_MemoryService_6C5400 = &g_mem_vtable; readflic_FileService_6C5404 = &g_file_vtable;
    if (readflic_Init_53A570(&g_share, &param) || readflic_Startup_53A5D7()) return MB_ERR_INIT;

    readpcx_Share_6C53F4 = &g_share; readpcx_Config_6C53F8 = NULL;
    readpcx_MemoryService_6C53EC = &g_mem_vtable; readpcx_FileService_6C53F0 = &g_file_vtable;
    if (readpcx_Init_539D80(&g_share, &param) || readpcx_Startup_539DE7()) return MB_ERR_INIT;

    readilbm_Share_6C5420 = &g_share; readilbm_Config_6C5BF8 = NULL;
    readilbm_MemoryService_6C5418 = &g_mem_vtable; readilbm_FileService_6C541C = &g_file_vtable;
    if (readilbm_Init_53BB00(&g_share, &param) || readilbm_Startup_53BB67()) return MB_ERR_INIT;

    readjpeg_Share_6C539C = &g_share; readjpeg_Config_6C53A0 = NULL;
    readjpeg_MemoryService_6C52C8 = &g_mem_vtable; readjpeg_FileService_6C5394 = &g_file_vtable;
    readjpeg_BitmapService_6C5398 = &g_imgbm_vtable;
    if (readjpeg_Init_536D90(&g_share, &param) || readjpeg_Startup_536DF7()) return MB_ERR_INIT;

    /* ---- readauto (the meta-reader; registers READANIM=insane_auto). ---- */
    readauto_Share_6C5C08 = &g_share; readauto_Config_6C5C0C = NULL;
    readauto_MemoryService_6C5C00 = &g_mem_vtable; readauto_FileService_6C5C04 = &g_file_vtable;
    if (readauto_Init_53C9A0(&g_share, &param) || readauto_Startup_53CA07())
        return MB_ERR_INIT;

    /* ---- Real INSANE bitmap module (SANM dst + blocky16 triple buffer). ---- */
    if (bitmap_InitBitmapModule_50D1D0(&g_share, &param) || bitmap_Startup_50D237())
        return MB_ERR_INIT;

    /* ---- blocky16 FLOBDEC video codec (registers FLOBDEC=insane_blocky16). ---- */
    if (blocky16_Init_52C5A0(&g_share, &param) || blocky16_Startup_52C6B4())
        return MB_ERR_INIT;
    blocky16_Configure_52C5E1(1, (void *)&sanm_blit_callback);

    /* ---- animframe (enumerates FLOBDEC + caches the blocky16 adapter). ---- */
    animframe_Share_708684         = &g_share;
    animframe_BitmapService_708680 = &bitmap_BitmapVtable_632AD0;
    animframe_MemoryService_70867C = &g_mem_vtable;
    animframe_DebugService_708688  = NULL;
    animframe_VideoService_70868C  = NULL;
    animframe_DecoderCount_6B0F14  = 0;
    if (animframe_InitAnimFrameModule_508D40(&g_share, &param) || animframe_Startup_508E47())
        return MB_ERR_INIT;

    g_initialised = 1;
    return MB_OK;
}

/* ================================================================== */
/*  Still-image decode.                                                */
/* ================================================================== */

/* Convert the decoded frame (addressable through g_img_caller) into a
   freshly-allocated BGRA buffer (B,G,R,A byte order). Returns malloc'd
   buffer or NULL. */
static unsigned char *to_bgra(int w, int h, const unsigned char *palette) {
    unsigned char *out;
    int i, n = w * h;
    if (!g_img_caller || !g_img_caller->pixels) return NULL;
    out = (unsigned char *)malloc((size_t)n * 4);
    if (!out) return NULL;

    if (g_img_caller->colorModel == 0) {
        /* Indexed: palette is 256 RGBA ints (byte order R,G,B,A) as written by
           the readers. out = B,G,R,A. */
        const unsigned char *px = (const unsigned char *)g_img_caller->pixels;
        for (i = 0; i < n; ++i) {
            unsigned char idx = px[i];
            const unsigned char *src = &palette[idx * 4];
            out[i * 4 + 0] = src[2];   /* B */
            out[i * 4 + 1] = src[1];   /* G */
            out[i * 4 + 2] = src[0];   /* R */
            out[i * 4 + 3] = 0xFF;
        }
    } else {
        /* RGB/RGBA: the engine converts the native pixels into its 32-bit
           ARGB32 scratch, which is laid out R,G,B,A in memory (RGBA8888).
           Swap R<->B per pixel to match the BGRA8888 the managed side wants.
           g_img_caller carries the real source format descriptor + channel
           shifts the engine built. */
        bitmap_ConvertToARGB32_52F874(g_img_caller->pixels, g_img_caller,
                                        (unsigned int)n, NULL, (unsigned int *)out);
        for (i = 0; i < n; ++i) {
            unsigned char r = out[i * 4 + 0];
            out[i * 4 + 0] = out[i * 4 + 2];   /* B */
            out[i * 4 + 2] = r;                /* R */
        }
    }
    return out;
}

/**
 * Decode a still image. readauto auto-detects the format by extension/magic.
 * @return MB_OK with *outBGRA / *w / *h set on success; free *outBGRA via
 *         scoundrel_media_Free. Negative MB_ERR_* on failure.
 */
MB_API int scoundrel_media_DecodeImage(const char *path, uint8_t **outBGRA, int *w, int *h) {
    rewire_services();
    struct readauto_wrapper *wrapper = NULL;
    struct insane_bitmap frame;
    unsigned char palette[1024];
    int width = 0, height = 0, dur = 0, fmt = 0, frames = 0;
    int rc;

    if (!path || !outBGRA || !w || !h) return MB_ERR_ARG;
    *outBGRA = NULL; *w = *h = 0;
    if (!g_initialised && scoundrel_media_Init() != MB_OK) return MB_ERR_INIT;

    rc = readauto_Open_53CC53(&wrapper, (char *)path);
    if (rc || !wrapper) return MB_ERR_OPEN;

    /* readbm + readjpeg leave the decode in their temp via BlitUp(caller->temp);
       the caller must alias the temp's buffer. Every other reader writes the
       caller's own buffer. */
    g_img_alias = ((void *)wrapper->reader == (void *)&readbm_ReadanimVtable_636950
                || (void *)wrapper->reader == (void *)&readjpeg_ReadanimVtable_6363C8);

    /* readauto_GetFrameInfo forwards to the sub-reader's GetFrameInfo (dims/fmt). */
    readauto_GetFrameInfo_53CE64(wrapper, &width, &height, &dur, &fmt, &frames);
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        readauto_Close_53CE03(&wrapper);
        return MB_ERR_DECODE;
    }

    /* The caller frame the reader fills. Pre-set as 8bpp indexed over its own
       buffer (the shape the no-temp readers gif/flic/pcx/ilbm expect); readers
       that Create a temp overwrite this format via mirror_into_caller. */
    g_img_sep = (unsigned char *)calloc((size_t)width * height, 4);
    if (!g_img_sep) { readauto_Close_53CE03(&wrapper); return MB_ERR_DECODE; }
    memset(&frame, 0, sizeof(frame));
    frame.pixels = g_img_sep; frame.width = width; frame.height = height;
    frame.bytesPerPixel = 1; frame.bitsPerPixel = 8; frame.stride = width; frame.colorModel = 0;
    g_img_caller = &frame;
    g_img_temp = NULL;
    memset(palette, 0, sizeof(palette));

    /* readauto_GetFrame forwards to the sub-reader's GetFrame (the decode). */
    rc = readauto_GetFrame_53CE98(wrapper, &frame, (hal_color_rgba *)palette);
    readauto_Close_53CE03(&wrapper);

    *outBGRA = rc ? NULL : to_bgra(width, height, palette);
    if (g_img_temp) bitmap_Free_50DAE8(&g_img_temp);
    free(g_img_sep);
    g_img_caller = NULL; g_img_temp = NULL; g_img_sep = NULL;
    if (!*outBGRA) return MB_ERR_DECODE;
    *w = width; *h = height;
    return MB_OK;
}

/* ================================================================== */
/*  SANM/SMUSH video decode.                                           */
/* ================================================================== */

static uint32_t be32(const unsigned char *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

#define MB_MAX_FRAMES 4096

struct mb_sanm {
    unsigned char *data;
    long           len;
    int            w, h;
    int            frameCount;
    int            frameOff[MB_MAX_FRAMES];   /* file offset of each FRME body */
    int            frameSize[MB_MAX_FRAMES];  /* FRME body size */
    struct insane_bitmap *dst;                /* 16bpp RGB565 decode target */
    int            lastFrame;                 /* highest frame currently in dst (-1 = none) */
    unsigned char *backup;                    /* last-good dst snapshot (restore on AV) */
};

/**
 * Open a SANM/SMUSH movie: parse the container, record every FRME chunk, and
 * create the decode target bitmap. Returns a handle via *outHandle.
 */
MB_API int scoundrel_media_SanmOpen(const char *path, void **outHandle, int *w, int *h, int *frameCount) {
    rewire_services();
    FILE *f;
    struct mb_sanm *s;
    long o, end;
    int rc;

    if (!path || !outHandle || !w || !h || !frameCount) return MB_ERR_ARG;
    *outHandle = NULL; *w = *h = *frameCount = 0;
    if (!g_initialised && scoundrel_media_Init() != MB_OK) return MB_ERR_INIT;

    f = fopen(path, "rb");
    if (!f) return MB_ERR_OPEN;
    s = (struct mb_sanm *)calloc(1, sizeof(*s));
    if (!s) { fclose(f); return MB_ERR_OPEN; }
    fseek(f, 0, SEEK_END); s->len = ftell(f); fseek(f, 0, SEEK_SET);
    s->data = (unsigned char *)malloc((size_t)s->len);
    if (!s->data || s->len < 16 || fread(s->data, 1, (size_t)s->len, f) != (size_t)s->len) {
        fclose(f); free(s->data); free(s); return MB_ERR_OPEN;
    }
    fclose(f);

    if (memcmp(s->data, "SANM", 4) != 0) { free(s->data); free(s); return MB_ERR_OPEN; }

    end = 8 + (long)be32(s->data + 4);
    if (end > s->len) end = s->len;
    o = 8;
    while (o + 8 <= end && s->frameCount < MB_MAX_FRAMES) {
        const unsigned char *p = s->data + o;
        uint32_t sz = be32(p + 4);
        if (memcmp(p, "SHDR", 4) == 0) {
            const unsigned char *b = p + 8;
            s->w = b[8] | (b[9] << 8);
            s->h = b[10] | (b[11] << 8);
        } else if (memcmp(p, "FRME", 4) == 0) {
            s->frameOff[s->frameCount]  = (int)(o + 8);
            s->frameSize[s->frameCount] = (int)sz;
            ++s->frameCount;
        }
        o = o + 8 + (long)sz;
        if (sz & 1) ++o;   /* word-aligned chunk bodies */
    }
    if (s->w <= 0) s->w = 640;
    if (s->h <= 0) s->h = 480;

    rc = bitmap_BitmapVtable_632AD0.Create_50D2C7(&s->dst, s->w, s->h, 3);  /* 16bpp RGB565 */
    if (rc || !s->dst) { free(s->data); free(s); return MB_ERR_DECODE; }
    s->lastFrame = -1;
    s->backup = (unsigned char *)malloc((size_t)s->w * s->h * 2);

    *outHandle = s;
    *w = s->w; *h = s->h; *frameCount = s->frameCount;
    return MB_OK;
}

/* SEH-wrapped single-FRME decode: the in-progress blocky16 motion-delta tile
   kernels can still access-violate, so an AV is caught here and reported as a
   failure instead of crashing the host editor. Returns 0 on a clean decode,
   -1 on a bad-header abort or a caught AV. The blit callback writes s->dst
   per block, so even a partially-decoded (then-AV) frame leaves real pixels. */
static int mb_sanm_decode_one(struct mb_sanm *s, int idx) {
    int outFlags1 = 0, outFlags2 = 0;
    unsigned char palette[1024];
    short rc16 = 0;
    memset(palette, 0, sizeof(palette));
    __try {
        rc16 = animframe_DecodeFrame_50931D(
            (int)(intptr_t)s->dst, 0, 0, 0, (char *)palette,
            &outFlags1, &outFlags2, 0, 0, 0,
            s->data + s->frameOff[idx], s->frameSize[idx]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return ((unsigned short)rc16 & 0x8000) ? -1 : 0;
}

/**
 * Decode SANM frame @p frameIndex into a BGRA buffer.
 *
 * SANM is motion-compensated: frame 0 is a keyframe, the rest are deltas off
 * the previous frame. We therefore decode SEQUENTIALLY, advancing the codec's
 * internal state from the last-shown frame up to @p frameIndex (restarting from
 * the keyframe when seeking backwards). Each frame is snapshotted before decode
 * and restored if the (in-progress) delta kernels access-violate, so the
 * preview always holds the last fully-decoded frame and the host never crashes.
 *
 * @return MB_OK with a buffer for the furthest frame reached (frame 0 always
 *         decodes); MB_ERR_DECODE only if even the keyframe fails.
 */
MB_API int scoundrel_media_SanmDecodeFrame(void *handle, int frameIndex, uint8_t **outBGRA) {
    rewire_services();
    struct mb_sanm *s = (struct mb_sanm *)handle;
    size_t frameBytes;
    const uint16_t *px;
    unsigned char *out;
    int i, n, start;

    if (!s || !outBGRA) return MB_ERR_ARG;
    *outBGRA = NULL;
    if (frameIndex < 0 || frameIndex >= s->frameCount) return MB_ERR_ARG;

    frameBytes = (size_t)s->w * s->h * 2;

    /* Seeking backwards (or first decode) restarts the stream from the keyframe:
       reset the codec, clear dst, and replay forward. */
    if (frameIndex <= s->lastFrame || s->lastFrame < 0) {
        blocky16_Reset_52C7AC();
        memset(s->dst->pixels, 0, frameBytes);
        s->lastFrame = -1;
        start = 0;
    } else {
        start = s->lastFrame + 1;
    }

    for (i = start; i <= frameIndex; ++i) {
        if (s->backup) memcpy(s->backup, s->dst->pixels, frameBytes);  /* snapshot */
        if (mb_sanm_decode_one(s, i) != 0) {
            /* Bad header or a caught AV in the delta kernels. Restore the last
               good frame and stop advancing -- the preview holds frame i-1. */
            if (s->backup) memcpy(s->dst->pixels, s->backup, frameBytes);
            if (i == 0) return MB_ERR_DECODE;   /* keyframe itself failed */
            break;
        }
        s->lastFrame = i;
    }

    /* RGB565 -> BGRA (whatever frame we reached). */
    px = (const uint16_t *)s->dst->pixels;
    n = s->dst->width * s->dst->height;
    out = (unsigned char *)malloc((size_t)n * 4);
    if (!out) return MB_ERR_DECODE;
    for (i = 0; i < n; ++i) {
        uint16_t v = px[i];
        unsigned r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, b = v & 0x1F;
        out[i * 4 + 0] = (unsigned char)((b << 3) | (b >> 2));   /* B */
        out[i * 4 + 1] = (unsigned char)((g << 2) | (g >> 4));   /* G */
        out[i * 4 + 2] = (unsigned char)((r << 3) | (r >> 2));   /* R */
        out[i * 4 + 3] = 0xFF;
    }
    *outBGRA = out;
    /* MB_ERR_DELTA signals "shown frame < requested" so the UI can note that
       the requested frame's delta could not be decoded yet. */
    return s->lastFrame >= frameIndex ? MB_OK : MB_ERR_DELTA;
}

/** Release a SANM handle. */
MB_API void scoundrel_media_SanmClose(void *handle) {
    struct mb_sanm *s = (struct mb_sanm *)handle;
    if (!s) return;
    if (s->dst) bitmap_BitmapVtable_632AD0.Free_50DAE8(&s->dst);
    free(s->backup);
    free(s->data);
    free(s);
}

/** Free a pixel buffer returned by scoundrel_media_DecodeImage / scoundrel_media_SanmDecodeFrame. */
MB_API void scoundrel_media_Free(uint8_t *buf) {
    free(buf);
}
