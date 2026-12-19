# ffpr · FFmpeg pull request reports

**Current version v2** · Bash 4+ · curl · jq 1.6+ · Linux

Run `ffpr 25291` to inspect a public pull request on FFmpeg's Forgejo server. GitHub hosts this utility. The script reads from `https://code.ffmpeg.org/api/v1/repos/FFmpeg/FFmpeg` without a token. It does not change branches, post comments or require a local FFmpeg checkout.

## Install or upgrade on Ubuntu

Install prerequisites and download the two files into a temporary directory. Review the script before installing it.

```bash
sudo apt-get update
sudo apt-get install -y bash curl jq coreutils grep gawk diffutils ca-certificates
work=$(mktemp -d)
cd "$work" || exit 1
base="https://raw.githubusercontent.com/rajeshgk/FFmpeg/ffpr-v2/ffpr"
curl -fsSLo ffmpeg-pr-v2.sh "$base/ffmpeg-pr-v2.sh"
curl -fsSLo SHA256SUMS "$base/SHA256SUMS"
sha256sum -c SHA256SUMS
less ffmpeg-pr-v2.sh
```

Press **q** to exit the viewer. If you already have a checkout, run the following from the directory containing this README and the script.

```bash
(
  set -eu
  sha256sum -c SHA256SUMS
  bash -n ffmpeg-pr-v2.sh
  mkdir -p "$HOME/.local/bin"
  dest="$HOME/.local/bin/ffpr"
  if [ -f "$dest" ]; then
    cp -p "$dest" "$dest.bak.$(date +%Y%m%d-%H%M%S)"
  fi
  install -m 755 ffmpeg-pr-v2.sh "$dest"
) && export PATH="$HOME/.local/bin:$PATH"
hash -r
command -v ffpr
ffpr --help
```

The checksum detects accidental changes. If a fresh terminal cannot find the command, add `export PATH="$HOME/.local/bin:$PATH"` once to ~/.bashrc and reopen the terminal. To uninstall, remove only ~/.local/bin/ffpr. To roll back, copy the chosen timestamped backup over that path.

## Run

```bash
ffpr                         # interactive prompt
ffpr 25291                   # numeric ID
ffpr '#25291'                # quote the hash in Bash
ffpr https://code.ffmpeg.org/FFmpeg/FFmpeg/pulls/25291
ffpr 25291 25251 25246 25489 # one full report plus related summaries
```

To display and save a report with a UTC timestamp, use Bash and preserve the script's exit status through tee.

```bash
(
  set -o pipefail
  pr=25291
  mkdir -p "$HOME/Downloads"
  ffpr "$pr" | tee "$HOME/Downloads/FFmpeg-PR-$pr-$(date -u +%Y%m%dT%H%M%SZ).txt"
)
```

For separate reports, run the script once per primary PR.

```bash
(
  out="$HOME/Downloads/FFmpeg-PR-Reports"
  mkdir -p "$out" || exit 1
  stamp=$(date -u +%Y%m%dT%H%M%SZ)
  for pr in 25168 25226 25245 25251 25291; do
    ffpr "$pr" > "$out/PR-$pr-$stamp.txt" || printf 'PR %s returned %s\n' "$pr" "$?" >&2
    sleep 2
  done
)
```

## Report format

Plain UTF-8 text goes to standard output. Network and parser diagnostics can also appear on standard error. Use `2>&1` before the pipe to include those in a saved log.

| Section | What to look for |
| --- | --- |
| Header | UTC collection time, URL, author, state, draft, mergeability, source and target SHAs, labels, assignees and requested reviewers |
| CI | Overall state, check counts, individual contexts, descriptions and job links for the original head SHA |
| Review history | Submission time, reviewer, decision, reviewed commit and dismissal flag. Compare with the head SHA. Automated reviews may be included. |
| Commits | Full SHA, author, timestamp and message |
| Changed files | Retrieved file count, additions, deletions and per-file status |
| References | Up to 20 unique references, explicit IDs first. Mentions in text can be incidental. |
| Description, reviews and comments | PR body, formal review bodies and discussion comments. Individual inline review threads are not fetched separately. |
| Footer | End marker and any incomplete-report notice. A changed head triggers a warning. |

### Example excerpt

From a December 2026 run. Current results will vary.

```text
State        open    Merged: false    Draft: false    Mergeable: true
Overall: success   Reported checks: 12
skipped: 1 | success: 11
Discussion comments retrieved: 5 | Formal reviews retrieved: 1
Retrieved 1 files | +9 -5
changed | +9 -5 | libavfilter/vf_xpsnr.c
```

A successful CI result can include skipped checks. Mergeability alone does not establish maintainer approval. Review bodies and discussion comments come from separate API endpoints. Their counts may differ from the header count.

## Exit codes and troubleshooting

| Code | Meaning | Action |
| --- | --- | --- |
| 0 | Report generated without detected collection warnings | Inspect CI and review results separately |
| 1 | Required tool or primary PR unavailable | Check prerequisites, PR ID and server access |
| 2 | Invalid input | Supply a positive number or FFmpeg pull URL |
| 3 | Partial report or changed head | Search for WARNING, then retry after checking the indicated section |

Unexpected shell or utility failures can return other nonzero codes. If the service rate-limits requests, pause batch runs. Reports may contain public email addresses and untrusted contributor text. Review before sharing and never execute commands copied from a report without inspecting them.

## Changes in v2

Uses pagination links and total-count headers when available, falling back to the requested 50-item page size. This avoids extra requests after a short final page. If a server silently caps page size without pagination headers, results may be truncated. The script flags repeated pages, unavailable sections and changes to the head during collection. It also prints separate discussion and review counts.

## Offline checks

From this directory, run `bash smoke-test.sh` to verify the checksum, syntax, temporary installation, pagination, invalid input and partial-report handling using simulated API responses.
