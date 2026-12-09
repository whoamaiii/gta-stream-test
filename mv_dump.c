/* mv_dump.c - proof of concept: extract H.264 motion vectors via FFmpeg
 * Build: clang -O2 mv_dump.c -I/opt/homebrew/include -L/opt/homebrew/lib \
 *        -lavformat -lavcodec -lavutil -lm -o mv_dump
 * Usage: ./mv_dump <video> [decoder_name]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/motion_vector.h>
#include <libavutil/hwcontext.h>
#include <libavutil/pixdesc.h>

static enum AVPixelFormat hw_pix_fmt;

static enum AVPixelFormat get_hw_format(AVCodecContext *ctx,
                                        const enum AVPixelFormat *pix_fmts)
{
    for (const enum AVPixelFormat *p = pix_fmts; *p != -1; p++)
        if (*p == hw_pix_fmt)
            return *p;
    fprintf(stderr, "WARNING: hw pix fmt not offered, falling back to software\n");
    return pix_fmts[0];
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <file> [decoder_name]\n", argv[0]);
        return 1;
    }
    const char *file = argv[1];
    const char *dec_name = argc > 2 && strcmp(argv[2], "hw") != 0 ? argv[2] : NULL;
    int use_hw = argc > 2 && strcmp(argv[2], "hw") == 0;
    if (use_hw) dec_name = NULL;

    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, file, NULL, NULL) < 0) {
        fprintf(stderr, "cannot open %s\n", file);
        return 1;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        fprintf(stderr, "no stream info\n");
        return 1;
    }
    int vi = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (vi < 0) {
        fprintf(stderr, "no video stream\n");
        return 1;
    }
    AVStream *st = fmt->streams[vi];

    const AVCodec *dec = dec_name ? avcodec_find_decoder_by_name(dec_name)
                                  : avcodec_find_decoder(st->codecpar->codec_id);
    if (!dec) {
        fprintf(stderr, "decoder not found: %s\n", dec_name ? dec_name : "default");
        return 1;
    }
    AVCodecContext *ctx = avcodec_alloc_context3(dec);
    if (!ctx) return 1;
    avcodec_parameters_to_context(ctx, st->codecpar);
    ctx->flags2 |= AV_CODEC_FLAG2_EXPORT_MVS;   /* <- the "crack" */
    if (use_hw) {
        for (int i = 0;; i++) {
            const AVCodecHWConfig *cfg = avcodec_get_hw_config(dec, i);
            if (!cfg) { fprintf(stderr, "decoder %s has no hw config\n", dec->name); return 1; }
            if (cfg->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX &&
                cfg->device_type == AV_HWDEVICE_TYPE_VIDEOTOOLBOX) {
                hw_pix_fmt = cfg->pix_fmt;
                break;
            }
        }
        AVBufferRef *hwdev = NULL;
        if (av_hwdevice_ctx_create(&hwdev, AV_HWDEVICE_TYPE_VIDEOTOOLBOX, NULL, NULL, 0) < 0) {
            fprintf(stderr, "cannot create videotoolbox hw device\n");
            return 1;
        }
        ctx->hw_device_ctx = av_buffer_ref(hwdev);
        av_buffer_unref(&hwdev);
        ctx->get_format = get_hw_format;
        fprintf(stderr, "hw mode: videotoolbox, hw pix fmt %s\n",
                av_get_pix_fmt_name(hw_pix_fmt));
    }
    if (avcodec_open2(ctx, dec, NULL) < 0) {
        fprintf(stderr, "cannot open decoder %s\n", dec->name);
        return 1;
    }
    fprintf(stderr, "decoder=%s  %dx%d\n", dec->name, ctx->width, ctx->height);

    AVPacket *pkt = av_packet_alloc();
    AVFrame  *frame = av_frame_alloc();

    long   frames = 0, total_mvs = 0, zero_mvs = 0;
    double coverage_sum = 0, mag_sum = 0;
    long   hist[5] = {0, 0, 0, 0, 0};  /* 16x16, 16x8/8x16, 8x8, 8x4/4x8, other */
    double t0 = now_ms();
    int    got_any_side = 0;

    while (av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index != vi) { av_packet_unref(pkt); continue; }
        avcodec_send_packet(ctx, pkt);
        av_packet_unref(pkt);
        while (avcodec_receive_frame(ctx, frame) >= 0) {
            frames++;
            AVFrameSideData *sd = av_frame_get_side_data(frame, AV_FRAME_DATA_MOTION_VECTORS);
            int n = sd ? (int)(sd->size / sizeof(AVMotionVector)) : 0;
            if (sd) got_any_side = 1;
            long   fzero = 0;
            double fmag = 0, fcover = 0;
            if (sd && n > 0) {
                AVMotionVector *mvs = (AVMotionVector *)sd->data;
                for (int i = 0; i < n; i++) {
                    AVMotionVector *m = &mvs[i];
                    double px = (double)m->motion_x / m->motion_scale;
                    double py = (double)m->motion_y / m->motion_scale;
                    double mag = sqrt(px * px + py * py);
                    fmag += mag;
                    if (mag < 0.5) fzero++;
                    fcover += (double)m->w * m->h;
                    if (m->w == 16 && m->h == 16) hist[0]++;
                    else if (m->w * m->h == 128)  hist[1]++;
                    else if (m->w == 8  && m->h == 8) hist[2]++;
                    else if (m->w * m->h == 32)   hist[3]++;
                    else                         hist[4]++;
                }
            }
            total_mvs += n; zero_mvs += fzero;
            coverage_sum += fcover / (double)(frame->width * frame->height);
            mag_sum += fmag;

            if (frames <= 3 || frames == 30) {
                printf("frame %4ld: %6d MVs | coverage %5.1f%% | avg |mv| %6.2f px | ~zero %ld | fmt %s%s\n",
                       frames, n,
                       100.0 * fcover / (double)(frame->width * frame->height),
                       n ? fmag / n : 0.0, fzero,
                       av_get_pix_fmt_name(frame->format),
                       frame->hw_frames_ctx ? " (hw)" : "");
                if (frames == 30 && n > 0) {
                    AVMotionVector *mvs = (AVMotionVector *)sd->data;
                    printf("  sample MVs of frame 30:\n");
                    for (int i = 0; i < 6 && i < n; i++)
                        printf("    src(%4d,%4d) -> dst(%4d,%4d)  block %2dx%-2d  mv=(%7.2f,%7.2f) px  scale=%d\n",
                               mvs[i].src_x, mvs[i].src_y, mvs[i].dst_x, mvs[i].dst_y,
                               mvs[i].w, mvs[i].h,
                               (double)mvs[i].motion_x / mvs[i].motion_scale,
                               (double)mvs[i].motion_y / mvs[i].motion_scale,
                               mvs[i].motion_scale);
                }
            }
            av_frame_unref(frame);
        }
    }
    avcodec_send_packet(ctx, NULL);
    while (avcodec_receive_frame(ctx, frame) >= 0) {
        AVFrameSideData *sd = av_frame_get_side_data(frame, AV_FRAME_DATA_MOTION_VECTORS);
        if (sd) got_any_side = 1;
        frames++;
        av_frame_unref(frame);
    }
    double dt = now_ms() - t0;

    printf("\n=== SUMMARY  decoder=%s ===\n", dec->name);
    printf("frames decoded        : %ld\n", frames);
    printf("MV side data present? : %s\n", got_any_side ? "YES" : "NO");
    printf("decode speed          : %.1f ms/frame (%.1f fps)\n",
           frames ? dt / frames : 0, dt > 0 ? frames / (dt / 1000.0) : 0);
    printf("avg MVs per frame     : %.0f\n", frames ? (double)total_mvs / frames : 0);
    printf("avg inter coverage    : %.1f%% of frame area\n", frames ? 100.0 * coverage_sum / frames : 0);
    printf("avg |mv| magnitude    : %.2f px\n", total_mvs ? mag_sum / total_mvs : 0);
    printf("zero/near-zero MVs    : %.1f%%\n", total_mvs ? 100.0 * zero_mvs / total_mvs : 0);
    printf("block partitions      : 16x16=%ld  16x8/8x16=%ld  8x8=%ld  8x4/4x8=%ld  other=%ld\n",
           hist[0], hist[1], hist[2], hist[3], hist[4]);

    av_frame_free(&frame);
    av_packet_free(&pkt);
    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    return 0;
}
