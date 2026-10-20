#!/usr/bin/env bash
# Validates a branch name: <type>/<short-kebab-description>, or main.
# Usage: scripts/check-branch-name.sh feature/usb-reenumeration
set -euo pipefail

branch="${1-}"
types='feature|fix|docs|refactor|perf|test|build|ci|chore'
pattern="^(${types})/[a-z0-9]+(-[a-z0-9]+)*$"

[[ "$branch" == "main" ]] && exit 0

if ! [[ "$branch" =~ $pattern ]]; then
  echo "Invalid branch name: \"$branch\"" >&2
  echo "  Expected: <type>/<short-kebab-description>" >&2
  echo "  Types:    ${types//|/, }" >&2
  echo "  Example:  feature/usb-reenumeration" >&2
  echo "  See CONTRIBUTING.md" >&2
  exit 1
fi
