# FFmpeg development PRs

Snapshot of all five open FFmpeg pull requests by rajeshgk on 19 December 2026 at 21:38 UTC. Each report covers the Forgejo head shown below. Follow the PR link for live results.

| PR | GitHub branch | Forgejo head | GitHub snapshot | Forgejo CI | Archive |
|---|---|---|---|---|---|
| [#25168](https://code.ffmpeg.org/FFmpeg/FFmpeg/pulls/25168) avformat/mov: preserve spherical metadata across sv3d and vexu boxes | [submit/mov-spherical-metadata-preservation](https://github.com/rajeshgk/FFmpeg/tree/submit/mov-spherical-metadata-preservation) | [62eddf11bf](https://code.ffmpeg.org/FFmpeg/FFmpeg/commit/62eddf11bffd7da7c2db478b9fff0074f08d1e19) | [45e044cfa9](https://github.com/rajeshgk/FFmpeg/commit/45e044cfa97ad32ed9ae01b3574a9ee905ac94c4) | Passed | [Report](25168/report.txt) · [Patch](25168/series.patch) |
| [#25226](https://code.ffmpeg.org/FFmpeg/FFmpeg/pulls/25226) fate: add RTP packet-size boundary regression tests | [test/rtp-packetsize-regression](https://github.com/rajeshgk/FFmpeg/tree/test/rtp-packetsize-regression) | [6302f269af](https://code.ffmpeg.org/FFmpeg/FFmpeg/commit/6302f269afdb09cd1da99657ccefc10524bc8691) | [e72beb4fcc](https://github.com/rajeshgk/FFmpeg/commit/e72beb4fcc17c88339309c2dd94705979b246fa0) | LoongArch64 pending | [Report](25226/report.txt) · [Patch](25226/series.patch) |
| [#25245](https://code.ffmpeg.org/FFmpeg/FFmpeg/pulls/25245) swscale/graph: propagate pass execution errors | [fix/swscale-pass-error-propagation](https://github.com/rajeshgk/FFmpeg/tree/fix/swscale-pass-error-propagation) | [7e7166ef2b](https://code.ffmpeg.org/FFmpeg/FFmpeg/commit/7e7166ef2b83f67b1d063f4beda4ca760cf7814b) | [878f71cc70](https://github.com/rajeshgk/FFmpeg/commit/878f71cc702d0dc77250f081c6c472892b995b39) | LoongArch64 pending | [Report](25245/report.txt) · [Patch](25245/series.patch) |
| [#25251](https://code.ffmpeg.org/FFmpeg/FFmpeg/pulls/25251) fate: add XPSNR high-bit-depth stride and highds regression tests | [test/xpsnr-highbitdepth-regression](https://github.com/rajeshgk/FFmpeg/tree/test/xpsnr-highbitdepth-regression) | [4cab55d922](https://code.ffmpeg.org/FFmpeg/FFmpeg/commit/4cab55d922657ee747cbc77df9d89952b5856f8b) | [a6cef5618a](https://github.com/rajeshgk/FFmpeg/commit/a6cef5618a8077c8340cc51db5b0dea72e4e14e7) | 8 failed | [Report](25251/report.txt) · [Patch](25251/series.patch) |
| [#25291](https://code.ffmpeg.org/FFmpeg/FFmpeg/pulls/25291) avfilter/xpsnr: fix reference stride and scalar highds activity | [fix/xpsnr-stride-highds](https://github.com/rajeshgk/FFmpeg/tree/fix/xpsnr-stride-highds) | [4a89d3399e](https://code.ffmpeg.org/FFmpeg/FFmpeg/commit/4a89d3399e0f0fc7fa26e84db23e5df1600e9429) | [9a35fe4efc](https://github.com/rajeshgk/FFmpeg/commit/9a35fe4efc755ae00eff281d1f108a58b390223a) | Passed | [Report](25291/report.txt) · [Patch](25291/series.patch) |

## Reading the archive

The development branches contain code only. GitHub commits were rebuilt on the corresponding Forgejo merge bases. Commit IDs differ because the commit metadata changed. Original patch series preserve authorship, messages and source IDs. The two XPSNR production fixes remain separate commits. See [manifest.json](manifest.json) for the full IDs and [SHA256SUMS](SHA256SUMS) for checksums.

* #25168 includes an automated lookup warning for #101860. The discussion identifies that number as a FATE run. It is not a missing source file or failed check on this revision.
* #25251 contains regression tests for fixes proposed in #25291. Check the failed job logs before attributing the failures to that dependency.
* CI and reviews refer to Forgejo. No local build or rerun of the FATE suite is implied.

To refresh a report locally, install [ffpr v2](https://github.com/rajeshgk/FFmpeg/tree/ffpr-v2/ffpr) and run `ffpr 25291` with the desired PR number. Check the reported head before comparing results.

