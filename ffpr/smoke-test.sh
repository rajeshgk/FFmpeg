#!/usr/bin/env bash
# Run from the directory containing ffmpeg-pr-v2.sh. No network needed.
set -euo pipefail
sha256sum -c SHA256SUMS
bash -n ffmpeg-pr-v2.sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
install -m 755 ffmpeg-pr-v2.sh "$tmp/ffpr"
export PATH="$tmp:$PATH"
cat > "$tmp/curl" <<'MOCK'
#!/usr/bin/env bash
case "${!#}" in
  */pulls/42) echo '{"number":42,"head":{"sha":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"},"mergeable":false}' ;;
  */status) echo '{"state":"success","total_count":1,"statuses":[{"status":"success","context":"test"}]}' ;;
  */comments*page=1*) echo '[{"id":1,"body":"First"}]'; echo 'Link: <page2>; rel="next"' > "$4" ;;
  */comments*page=2*) echo '[{"id":2,"body":"Second"}]' ;;
  */files*page=1*) [[ -z ${FAIL:-} ]] || exit 22; echo '[{"filename":"example","additions":9,"deletions":5}]' ;;
  *page=1*) echo '[]' ;;
  *) exit 22 ;;
esac
MOCK
chmod +x "$tmp/curl"
ffpr 42 > "$tmp/report"
grep -q 'Discussion comments retrieved: 2' "$tmp/report"
grep -q 'Mergeable: false' "$tmp/report"
grep -q 'Retrieved 1 files | +9 -5' "$tmp/report"
status=0
FAIL=1 ffpr '#42' > "$tmp/report" || status=$?
[[ $status == 3 ]]
grep -q 'WARNING: files' "$tmp/report"
status=0
ffpr invalid >/dev/null 2>&1 || status=$?
[[ $status == 2 ]]
echo 'Offline checks passed'
