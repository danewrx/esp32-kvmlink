#!/usr/bin/env bash
set -euo pipefail

branch="${1-}"
types='feat|fix|docs|style|refactor|perf|test|build|ci|chore|revert'
pattern="^(${types})/[a-z0-9]+(-[a-z0-9]+)*$"

[[ "$branch" == "main" ]] && exit 0

if ! [[ "$branch" =~ $pattern ]]; then
  echo "Invalid branch name: \"$branch\"" >&2
  echo "  Expected: <type>/<short-kebab-description>" >&2
  echo "  Types:    ${types//|/, }" >&2
  echo "  Example:  feat/usb-reenumeration" >&2
  echo "  See CONTRIBUTING.md" >&2
  exit 1
fi
