// SPDX-License-Identifier: GPL-2.0-or-later
// Convert an RGB48LE render block to a 10-bit master at the point of capture.
// Mirrors tools/render_shots.py::encoder. The SHA-256 is over the 3 YUV planes
// in presentation order BEFORE compression. The receiver must decode and verify it.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include <libavutil/mem.h>
#include <libavutil/sha.h>
#include <libswscale/swscale.h>
#include <x264.h>

static int emit(x264_t* encoder, x264_picture_t* pic) {
    x264_nal_t* nal = NULL;
    x264_picture_t out;
    int n = 0;
    int bytes = x264_encoder_encode(encoder, &nal, &n, pic, &out);
    if (bytes < 0)
        return 0;
    for (int k = 0; k < n; ++k) {
        size_t size = (size_t)nal[k].i_payload;
        if (fwrite(nal[k].p_payload, 1, size, stdout) != size)
            return 0;
    }
    return 1;
}

static int bounded(const char* s, int max) {
    char* end = NULL;
    long x = strtol(s, &end, 10);
    return s != end && !*end && x > 0 && x <= max ? (int)x : 0;
}

int main(int argc, char** argv) {
    if (argc != 3)
        return 1;
    const int w = bounded(argv[1], 1920), h = w * 9 / 16;
    const int frames = bounded(argv[2], 24);
    if (!frames || w < 640 || w % 16 != 0)
        return 2;
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0)
        return 3;
#endif
    const int flags = SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT;
    struct SwsContext* ctx =
        sws_getContext(w, h, AV_PIX_FMT_RGB48LE, w, h, AV_PIX_FMT_YUV444P10LE, flags, NULL, NULL, NULL);
    const int* coeff = sws_getCoefficients(SWS_CS_ITU709);
    if (!ctx || sws_setColorspaceDetails(ctx, coeff, 1, coeff, 0, 0, 1 << 16, 1 << 16) < 0)
        return 4;

    x264_param_t p;
    if (x264_param_default_preset(&p, "veryfast", NULL))
        return 5;
    p.i_width = w;
    p.i_height = h;
    p.i_bitdepth = 10;
    p.i_csp = X264_CSP_I444 | X264_CSP_HIGH_DEPTH;
    p.i_threads = 2;
    p.i_log_level = X264_LOG_ERROR;
    p.i_fps_num = p.i_timebase_den = 24;
    p.i_fps_den = p.i_timebase_num = 1;
    p.b_vfr_input = 0;
    p.b_repeat_headers = p.b_annexb = 1;
    p.i_keyint_max = 24;
    p.i_bframe = 0;
    p.rc.i_rc_method = X264_RC_CQP;
    p.rc.i_qp_constant = 0;
    p.vui.b_fullrange = 0;
    p.vui.i_colmatrix = p.vui.i_transfer = p.vui.i_colorprim = 1;
    p.vui.i_sar_width = p.vui.i_sar_height = 1;
    x264_picture_t pic;
    if (x264_picture_alloc(&pic, p.i_csp, w, h) < 0)
        return 6;
    x264_t* encoder = x264_encoder_open(&p);
    if (!encoder)
        return 7;
    const int stride[] = {6 * w, 0, 0, 0};
    const size_t bytes = stride[0] * (size_t)h;
    uint8_t* rgb = av_mallocz(bytes + 64);
    const uint8_t* src[] = {rgb, NULL, NULL, NULL};
    struct AVSHA* hash = av_sha_alloc();
    if (!rgb || !hash || av_sha_init(hash, 256) < 0)
        return 8;
    int code = 0;
    for (int f = 0; f < frames; ++f) {
        if (fread(rgb, 1, bytes, stdin) != bytes) {
            code = 9;
            break;
        }
        if (sws_scale(ctx, src, stride, 0, h, pic.img.plane, pic.img.i_stride) != h) {
            code = 10;
            break;
        }
        for (int c = 0; c < 3; ++c) {
            for (int y = 0; y < h; ++y) {
                av_sha_update(hash, pic.img.plane[c] + y * pic.img.i_stride[c], 2U * w);
            }
        }
        pic.i_pts = f;
        if (!emit(encoder, &pic)) {
            code = 11;
            break;
        }
    }
    if (!code && (fgetc(stdin) != EOF || ferror(stdin)))
        code = 12;
    while (!code && x264_encoder_delayed_frames(encoder)) {
        if (!emit(encoder, NULL))
            code = 13;
    }
    if (fflush(stdout) != 0)
        code = 14;
    if (!code) {
        uint8_t buf[32];
        av_sha_final(hash, buf);
        for (int j = 0; j < 32; ++j)
            fprintf(stderr, "%02x", buf[j]);
        fputc('\n', stderr);
    }
    av_free(hash);
    av_free(rgb);
    x264_encoder_close(encoder);
    x264_picture_clean(&pic);
    sws_freeContext(ctx);
    return code;
}
