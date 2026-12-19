/*
 * RTP packet-size boundary regression tests.
 *
 * This file is part of FFmpeg.
 *
 * FFmpeg is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * FFmpeg is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with FFmpeg; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#include <stdio.h>
#include <string.h>

#include "libavformat/avformat.h"
#include "libavutil/mem.h"

typedef struct Output {
    int max_packet_size;
    int packets;
    int rtcp_packets;
} Output;

static int write_packet(void *opaque, const uint8_t *buf, int size)
{
    Output *out = opaque;

    /*
     * RTCP sender reports are independent control packets.
     * The RTP media packet-size limit does not apply to them.
     */
    if (size >= 8 &&
        (buf[0] >> 6) == 2 &&
        buf[1] == 200 &&
        ((buf[2] << 8) | buf[3]) == 6) {
        out->rtcp_packets++;
        return size;
    }

    if (size > out->max_packet_size)
        out->max_packet_size = size;

    out->packets++;
    return size;
}

static int run_case(enum AVCodecID codec_id, int packet_size,
                    int write_payload)
{
    AVFormatContext *fmt = NULL;
    AVIOContext *avio = NULL;
    AVStream *st;
    Output output = { 0 };
    uint8_t *buffer = NULL;
    AVPacket *pkt = NULL;
    int ret;
    int result = 1;
    int header_written = 0;
    int packet_written = 0;

    ret = avformat_alloc_output_context2(&fmt, NULL, "rtp", NULL);
    if (ret < 0 || !fmt)
        goto end;

    st = avformat_new_stream(fmt, NULL);
    if (!st)
        goto end;

    st->codecpar->codec_id = codec_id;

    if (codec_id == AV_CODEC_ID_PCM_S16BE ||
        codec_id == AV_CODEC_ID_MP2) {
        st->codecpar->codec_type = AVMEDIA_TYPE_AUDIO;
        st->codecpar->sample_rate = 44100;
        st->codecpar->ch_layout.nb_channels = 1;
    } else {
        st->codecpar->codec_type = AVMEDIA_TYPE_VIDEO;
        st->codecpar->width = 64;
        st->codecpar->height = 64;
    }

    buffer = av_malloc(4096);
    if (!buffer)
        goto end;

    avio = avio_alloc_context(buffer, 4096, 1, &output,
                              NULL, write_packet, NULL);
    if (!avio)
        goto end;
    buffer = NULL;

    avio->max_packet_size = packet_size;
    fmt->pb = avio;
    fmt->flags |= AVFMT_FLAG_CUSTOM_IO;
    fmt->packet_size = packet_size;

    ret = avformat_write_header(fmt, NULL);
    if (ret >= 0)
        header_written = 1;

    /*
     * MPEG video and audio must reject undersized RTP packets at header
     * initialization. Avoid writing those invalid packets because older
     * implementations can enter nonterminating packetization loops.
     *
     * PCM sample alignment is checked during packet writing, so PCM
     * rejection cases must still exercise av_write_frame().
     */
    if (ret >= 0 && write_payload) {
        pkt = av_packet_alloc();
        if (!pkt)
            goto end;

        ret = av_new_packet(pkt, 128);
        if (ret < 0)
            goto end;

        memset(pkt->data, 0x55, pkt->size);
        pkt->stream_index = 0;
        pkt->pts = 0;
        pkt->dts = 0;
        pkt->duration = 1;

        packet_written = 1;
        ret = av_write_frame(fmt, pkt);
    }

    if (avio)
        avio_flush(avio);

    printf("%-12s size=%-3d header=%s write=%s packets=%d max_size=%d rtcp=%d\n",
           avcodec_get_name(codec_id), packet_size,
           header_written ? "ok" : "error",
           !packet_written ? "skipped" : ret < 0 ? "error" : "ok",
           output.packets, output.max_packet_size, output.rtcp_packets);
    result = 0;

end:
    if (header_written && ret >= 0)
        av_write_trailer(fmt);

    av_packet_free(&pkt);

    if (fmt)
        fmt->pb = NULL;

    if (avio) {
        av_freep(&avio->buffer);
        avio_context_free(&avio);
    }

    av_free(buffer);
    avformat_free_context(fmt);

    return result;
}

int main(int argc, char **argv)
{
    int failures = 0;
    int header_only = argc == 2 &&
                      !strcmp(argv[1], "--header-only");

    if (argc > 1 && !header_only) {
        fprintf(stderr, "Usage: %s [--header-only]\n", argv[0]);
        return 2;
    }

    failures += run_case(AV_CODEC_ID_MPEG1VIDEO, 16, 0);
    failures += run_case(AV_CODEC_ID_MPEG1VIDEO, 17, 1);
    failures += run_case(AV_CODEC_ID_MP2, 16, 0);
    failures += run_case(AV_CODEC_ID_MP2, 17, 1);
    failures += run_case(AV_CODEC_ID_MP2, 140, 1);

    /*
     * PCM rejection occurs during packet writing. Older RTP muxers
     * can enter a nonterminating loop when the payload cannot fit
     * a complete sample. Skip PCM in header-only baseline mode.
     */
    if (!header_only) {
        failures += run_case(AV_CODEC_ID_PCM_S16BE, 13, 1);
        failures += run_case(AV_CODEC_ID_PCM_S16BE, 14, 1);
    }

    return failures ? 1 : 0;
}
