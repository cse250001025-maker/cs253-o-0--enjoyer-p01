#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."

case "${1:-}" in
    "") make app ;;
    --test) make app integration-test ;;
    *) echo "Usage: bash scripts/build.sh [--test]" >&2; exit 2 ;;
esac
