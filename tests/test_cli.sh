#!/usr/bin/env bash
set -euo pipefail

printf 'on:\n  push:\n    branches: [main]\n' | ./cyaml -
if printf 'on:\n\tpush:\n' | ./cyaml - 2>/dev/null; then
  echo "expected failure on tab" >&2
  exit 1
fi
echo "[OK] cyaml CLI checks passed."
