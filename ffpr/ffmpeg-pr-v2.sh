#!/usr/bin/env bash
# Read-only FFmpeg Forgejo report. Requires Bash, curl and jq 1.6+.
set -euo pipefail
usage() {
  echo "Usage: bash ffmpeg-pr.sh [NUMBER | '#NUMBER' | FFmpeg PR URL] [related numbers ...]"
  echo "Without arguments, enter the PR at the prompt. Redirect stdout to save a report."
  echo "Exit 0 = report generated, 1 = fatal error, 2 = invalid input, 3 = incomplete report."
}
case ${1:-} in -h|--help) usage; exit 0;; esac
for tool in curl jq; do command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 1; }; done
if (( !$# )); then read -rp 'FFmpeg PR number or URL: ' input || exit 2; set -- "$input"; fi
ids=()
for input in "$@"; do
  if [[ $input =~ ^#?([1-9][0-9]*)$ ]] ||
     [[ $input =~ ^https://code\.ffmpeg\.org/FFmpeg/FFmpeg/pulls/([1-9][0-9]*)($|[/?#]) ]]; then
    ids+=("${BASH_REMATCH[1]}")
  else usage >&2; exit 2; fi
done
pr=${ids[0]}
api=https://code.ffmpeg.org/api/v1/repos/FFmpeg/FFmpeg
web=https://code.ffmpeg.org/FFmpeg/FFmpeg
umask 077
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
rc=0
section() { printf '\n========== %s ==========\n' "$1"; }
warn() { printf 'WARNING: %s\n' "$*"; rc=3; }
fetch() {
  : > "$tmp/headers"
  curl -q -fsS -D "$tmp/headers" --connect-timeout 10 --max-time 30 --retry 2 --retry-max-time 60 "$api/$1" > "$tmp/raw" &&
  jq -ce "$2" "$tmp/raw" > "$tmp/validated" &&
  mv "$tmp/validated" "$tmp/$3"
}
# Prefer Link and X-Total-Count. Fall back to requested page size.
pages() {
  local path=$1 name=$2 page=1 count=0 n total more
  : > "$tmp/$name"
  while :; do
    if ! fetch "$path?page=$page&limit=50" 'select(type=="array")' batch; then
      warn "$name unavailable or incomplete at page $page"; break
    fi
    n=$(jq length "$tmp/batch")
    total=$(awk 'tolower($1)=="x-total-count:" {gsub(/[^0-9]/,"",$2); t=$2} END{print t}' "$tmp/headers")
    more=0
    if grep -Eiq '^link:.*rel="?next"?([,;[:space:]]|$)' "$tmp/headers"; then more=1; fi
    if (( n == 0 )); then
      if (( more || count < ${total:-0} )); then warn "$name ended before the advertised last page"; fi
      break
    fi
    if (( page>1 )) && cmp -s "$tmp/batch" "$tmp/prev"; then
      warn "$name pagination repeated at page $page"; break
    fi
    jq -c '.[]' "$tmp/batch" >> "$tmp/$name"
    ((count+=n))
    if (( !more )); then
      if [[ -n $total ]]; then
        if (( count >= total )); then break; fi
      elif grep -iq '^link:' "$tmp/headers" || (( n < 50 )); then
        break
      fi
    fi
    mv "$tmp/batch" "$tmp/prev"
    ((++page))
  done
}
report() {
  fetch "pulls/$pr" "select(.number==$pr and (.head.sha|type)==\"string\")" meta ||
    { echo "Cannot read FFmpeg PR #$pr. Check the number and network." >&2; exit 1; }
  sha=$(jq -er '.head.sha | select(test("^[0-9a-fA-F]{40,64}$"))' "$tmp/meta")
  section "FFmpeg PR #$pr   $(date -u +%FT%TZ)"
  echo "$web/pulls/$pr"
  jq -r '"\(.title)
Author       \(.user.login)
State        \(.state)    Merged: \(.merged)    Draft: \(.draft)    Mergeable: \(.mergeable)
Source       \(.head.repo.full_name // "unknown") / \(.head.ref)
Head SHA     \(.head.sha)
Target       \(.base.ref)  \(.base.sha // "")
Created      \(.created_at)
Updated      \(.updated_at)
Comments     \(.comments)
Labels       \([.labels[]?.name] | join(", "))
Milestone    \(.milestone.title // "-")
Assignees    \([.assignees[]?.login] | join(", "))
Requested    \([.requested_reviewers[]?.login] | join(", "))",
  (if .merged then "Merged by \(.merged_by.login) at \(.merged_at)  \(.merge_commit_sha)" else empty end)' "$tmp/meta"
  section "CI for $sha"
  if fetch "commits/$sha/status" 'select(.state and (.statuses==null or (.statuses|type)=="array"))' ci; then
    jq -r '"Overall: \(.state)   Reported checks: \(.total_count // "unknown")",
      ((.statuses // []) | if length==0 then "No check details returned" else
      (group_by(.status) | map("\(.[0].status): \(length)") | join(" | ")),
      (sort_by(if .status=="success" or .status=="skipped" then 1 else 0 end)[] |
       "\(.status|ascii_upcase) | \(.context) | \(.description // "")",
       (.target_url // "" | if startswith("/") then "https://code.ffmpeg.org"+. elif length>0 then . else empty end))
      end)' "$tmp/ci"
    if jq -e '.total_count > (.statuses|length)' "$tmp/ci" >/dev/null; then warn "Only part of the CI list was returned"; fi
  else warn "CI unavailable"; fi
  pages "pulls/$pr/reviews" reviews
  pages "issues/$pr/comments" comments
  pages "pulls/$pr/commits" commits
  pages "pulls/$pr/files" files
  printf 'Discussion comments retrieved: %s | Formal reviews retrieved: %s\n' "$(wc -l < "$tmp/comments")" "$(wc -l < "$tmp/reviews")"
  section "Review history (automated approvals may be included)"
  jq -sr 'if length==0 then "No reviews retrieved" else .[] |
    "\(.submitted_at) | \(.user.login) | \(.state) | commit \(.commit_id // "unspecified") | dismissed: \(.dismissed)" end' "$tmp/reviews"
  section "Commits"
  jq -r '"\(.sha) | \(.commit.author.name) | \(.commit.author.date)\n\(.commit.message)\n"' "$tmp/commits"
  section "Changed files"
  jq -sr '"Retrieved \(length) files | +\(map(.additions)|add // 0) -\(map(.deletions)|add // 0)",
    (.[] | "\(.status) | +\(.additions) -\(.deletions) | \(.filename)")' "$tmp/files"
  section "Referenced PRs and issues (mentions do not establish dependencies)"
  {
    printf '%s\n' "${ids[@]}"
    jq -r '(.body // .commit.message // "") | scan("(?:^|[^A-Za-z0-9_/])#([1-9][0-9]*)\\b|https://code[.]ffmpeg[.]org/FFmpeg/FFmpeg/(?:pulls|issues)/([1-9][0-9]*)\\b") | .[] | select(.!=null)' "$tmp"/{meta,reviews,comments,commits}
  } | awk -v id="$pr" '$0!=id && !seen[$0]++' > "$tmp/refs"
  if [[ ! -s $tmp/refs ]]; then echo "No references found"; fi
  count=0
  while read -r id; do
    if (( ++count > 20 )); then warn "Showing first 20 references only. Pass priority IDs explicitly."; break; fi
    if ! fetch "issues/$id" "select(.number==$id)" ref; then warn "Cannot retrieve #$id"; continue; fi
    if jq -e '.pull_request' "$tmp/ref" >/dev/null; then
      if fetch "pulls/$id" "select(.number==$id)" related; then
        jq -r '"PR #\(.number) | \(.title) | \(.user.login) | \(.state) | merged: \(.merged) | mergeable: \(.mergeable) | updated: \(.updated_at)\n\(.html_url)"' "$tmp/related"
      else warn "Cannot retrieve PR #$id"; fi
    else jq -r '"Issue #\(.number) | \(.title) | \(.state) | \(.html_url)"' "$tmp/ref"; fi
  done < "$tmp/refs"
  section "Description"
  jq -r '.body // ""' "$tmp/meta"
  for name in reviews comments; do
    section "$name (full text)"
    jq -r '"--- \(.user.login) | \(.state // "comment") | \(.submitted_at // .created_at) | updated: \(.updated_at // "-")\n\(.html_url // "")\n\(.body // "")\n"' "$tmp/$name"
  done
  if ! fetch "pulls/$pr" 'select(.head.sha)' final; then warn "Could not recheck PR head"
  elif [[ $(jq -r '.head.sha' "$tmp/final") != "$sha" ]]; then warn "Head changed during collection. Rerun before relying on CI."; fi
  section "End of report"
  if (( rc )); then echo "Incomplete report. See warnings above."; fi
  return "$rc"
}
# Strip terminal control codes from remote text while preserving newlines and tabs.
report | LC_ALL=C tr -d '\000-\010\013-\037\177'
