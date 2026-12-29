#!/usr/bin/env bash
# check_changelog.sh <X.Y.Z> [file]: fails unless the changelog has a non-empty "## [X.Y.Z]" section.
set -euo pipefail

version="${1:?usage: check_changelog.sh <X.Y.Z> [file]}"
file="${2:-CHANGELOG.md}"

if ! awk -v heading="## [$version]" '
  index($0, heading) == 1 { inside = 1; next }
  /^## / { inside = 0 }
  inside && /^- / { found = 1 }
  END { exit !found }
' "$file"; then
  echo "::error::$file needs a '## [$version]' section with at least one entry."
  exit 1
fi
echo "$file describes $version"
