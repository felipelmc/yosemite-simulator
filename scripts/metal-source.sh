#!/bin/bash
# Expand local shader modules before signing. The app compiles this single source at startup.
set -euo pipefail
cd "$(dirname "$0")/.."
while IFS= read -r line; do
  if [[ "$line" =~ ^#include\ \"([a-zA-Z0-9]+\.metal)\"$ ]]; then
    cat "native/${BASH_REMATCH[1]}"
    printf '\n'
  else
    printf '%s\n' "$line"
  fi
done < native/Park.metal
