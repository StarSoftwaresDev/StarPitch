#!/usr/bin/env bash
# Checks that work on Linux. Exit non-zero on any failure.
set -u
cd "$(dirname "$0")/.." || exit 1
fail=0
ok()   { echo "PASS: $*"; }
bad()  { echo "FAIL: $*"; fail=1; }
warn() { echo "WARN: $*"; }

UI=ui/index.html
if [ -f "$UI" ]; then ok "$UI exists"; else bad "$UI missing"; fi

if [ -f "$UI" ]; then
  grep -qi '<!DOCTYPE html>' "$UI" && ok "doctype" || bad "doctype missing"
  grep -qi '</html>' "$UI" && ok "closing </html>" || bad "closing </html> missing"
  grep -q 'Press Start 2P' "$UI" && ok "font Press Start 2P" || bad "font Press Start 2P missing"
  grep -q 'VT323' "$UI" && ok "font VT323" || warn "font VT323 not used in $UI yet"
  for c in FFC933 151513 0B2A4A F0EEDD 2A8AD8 4FB0EA FF6FA8; do
    grep -qi "#$c" "$UI" && ok "brand color #$c" || warn "brand color #$c not used in $UI"
  done
  if command -v node >/dev/null 2>&1; then
    # Syntax-check inline scripts.
    node -e '
      const fs=require("fs"),vm=require("vm");
      const h=fs.readFileSync(process.argv[1],"utf8");
      const re=/<script(?![^>]*\bsrc=)[^>]*>([\s\S]*?)<\/script>/gi;let m,n=0;
      while((m=re.exec(h))){n++;new vm.Script(m[1]);}
      console.log("inline scripts parsed: "+n);' "$UI" && ok "inline JS syntax" || bad "inline JS syntax error"
  else
    warn "node not found, skipping JS syntax check"
  fi
fi

if command -v shellcheck >/dev/null 2>&1; then
  shellcheck -S warning scripts/*.sh Installer/*.sh && ok "shellcheck" || bad "shellcheck"
else
  warn "shellcheck not found, skipped"
fi

if command -v python3 >/dev/null 2>&1; then
  python3 -I -c 'import json;json.load(open(".claude/settings.json"))' && ok ".claude/settings.json valid JSON" || bad ".claude/settings.json invalid"
  if python3 -I -c 'import yaml' 2>/dev/null; then
    for f in .github/workflows/*.yml; do
      python3 -I -c 'import sys,yaml;yaml.safe_load(open(sys.argv[1]))' "$f" && ok "yaml $f" || bad "yaml $f"
    done
  fi
fi

warn "not verifiable on Linux: macOS CMake build, AU/VST3 (done by build.yml on macos-latest)"
[ "$fail" -eq 0 ] && echo "ALL CHECKS PASSED" || echo "CHECKS FAILED"
exit "$fail"
