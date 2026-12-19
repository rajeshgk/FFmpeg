/*
 * swscale graph error propagation regression tests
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

#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "libavutil/error.h"
#include "libavutil/frame.h"
#include "libavutil/pixfmt.h"
#include "libswscale/graph.h"

typedef struct TestState {
    int setup_error;
    int setup_calls;
    int error;
    int fail_y;
    atomic_int calls;
    atomic_int failures;
    atomic_int last_h;
} TestState;

static const char *status(int ret)
{
    switch (ret) {
    case 0:               return "OK";
    case AVERROR(EINVAL): return "EINVAL";
    case AVERROR(ENOMEM): return "ENOMEM";
    default:              return "unexpected";
    }
}

static int test_setup(const SwsFrame *out, const SwsFrame *in,
                      const SwsPass *pass)
{
    TestState *s = pass->priv;

    s->setup_calls++;
    return s->setup_error;
}

static int test_run(const SwsFrame *out, const SwsFrame *in,
                    int y, int h, const SwsPass *pass)
{
    TestState *s = pass->priv;

    atomic_fetch_add(&s->calls, 1);
    if (y + h == pass->lines)
        atomic_store(&s->last_h, h);
    if (s->error && y == s->fail_y) {
        atomic_fetch_add(&s->failures, 1);
        return s->error;
    }
    return 0;
}

static void observe(const char *name, SwsGraph *graph, AVFrame *frame,
                    TestState *first, TestState *second)
{
    int ret = ff_sws_graph_run(graph, frame, frame);

    printf("%s %s setup=%d failures=%d downstream=%d", name, status(ret),
           first->setup_calls, atomic_load(&first->failures),
           atomic_load(&second->calls));
    /* Other slices may already be running when one fails. */
    if (!first->error || graph->num_threads == 1)
        printf(" calls=%d last_h=%d", atomic_load(&first->calls),
               atomic_load(&first->last_h));
    putchar('\n');
}

static int run_case(const char *name, int threads, int height, int error,
                    int fail_y, int setup_error, int downstream, int recover)
{
    TestState first = { .error = error, .fail_y = fail_y, .setup_error = setup_error };
    TestState second = { 0 };
    AVFrame frame = { .format = AV_PIX_FMT_GRAY8, .width = 4, .height = height };
    SwsFormat fmt = ff_fmt_from_frame(&frame, 0);
    SwsContext *ctx = sws_alloc_context();
    SwsGraph *graph = ff_sws_graph_alloc();
    SwsPass *pass;
    int ret = AVERROR(ENOMEM);

    if (!ctx || !graph)
        goto done;
    ctx->threads = threads;
    ret = ff_sws_graph_init(graph, ctx, &fmt, &fmt);
    if (ret < 0)
        goto done;
    if (!graph->noop || graph->num_passes != 1 ||
        (threads > 1 && (!graph->slicethread || graph->passes[0]->num_slices < 2))) {
        ret = AVERROR(EINVAL);
        goto done;
    }

    /* Keep the production slice worker and the copy pass's slice geometry. */
    pass = graph->passes[0];
    pass->run   = test_run;
    pass->setup = test_setup;
    pass->priv  = &first;
    if (downstream) {
        SwsPass *next;

        ret = ff_sws_graph_add_pass(graph, fmt.format, fmt.width, height,
                                    pass, 0, 0, test_run, NULL, &second, NULL, &next);
        if (ret < 0)
            goto done;
    }

    observe(name, graph, &frame, &first, &second);
    if (recover) {
        first.error = 0;
        first.setup_calls = 0;
        atomic_store(&first.calls, 0);
        atomic_store(&first.failures, 0);
        atomic_store(&first.last_h, 0);
        atomic_store(&second.calls, 0);
        observe("recovery", graph, &frame, &first, &second);
    }
    ret = 0;

done:
    if (ret < 0)
        fprintf(stderr, "%s: graph initialization failed (%d)\n", name, ret);
    ff_sws_graph_free(&graph);
    sws_free_context(&ctx);
    return ret < 0;
}

int main(int argc, char **argv)
{
    const int invalid = AVERROR(EINVAL);
    const int nomem   = AVERROR(ENOMEM);

    if (argc == 1) {
        return run_case("single-success", 1, 8, 0,       0, 0,       0, 0) ||
               run_case("single-einval",  1, 8, invalid, 0, 0,       0, 0) ||
               run_case("single-enomem",  1, 8, nomem,   0, 0,       0, 0) ||
               run_case("setup-error",    1, 8, 0,       0, invalid, 1, 0) ||
               run_case("first-error",    1, 8, invalid, 0, 0,       1, 0) ||
               run_case("two-pass",       1, 8, 0,       0, 0,       1, 0) ||
               run_case("single-line",    1, 1, 0,       0, 0,       0, 0);
    }
    if (argc != 2 || strcmp(argv[1], "threaded"))
        return 1;

    return run_case("success",     4, 8, 0,       0, 0, 0, 0) ||
           run_case("einval",      4, 8, invalid, 0, 0, 0, 0) ||
           run_case("enomem",      4, 8, nomem,   0, 0, 0, 0) ||
           run_case("first-error", 4, 8, invalid, 0, 0, 1, 0) ||
           run_case("later-error", 4, 8, invalid, 4, 0, 1, 1) ||
           run_case("odd-height",  4, 7, 0,       0, 0, 0, 0);
}
