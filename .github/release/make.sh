#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# files.txt: sum, address. title.txt: tag, "test" or "final", title. notes.md: the words. Nothing is replaced: a release that has its files stays.
set -eu
cd "$(dirname "$0")"; here=$PWD
read -r tag kind title < title.txt
if [ "${GITHUB_EVENT_NAME:-}" = release ] && [ "${GITHUB_REF_NAME:-}" != "$tag" ]; then echo "${GITHUB_REF_NAME:-} is not the version here, $tag"; exit 1; fi
have=$(gh release view "$tag" --json assets --jq '.assets | length' 2> /dev/null) || have=none
case $have in none | 0) ;; *) echo "$tag has its files already"; exit 0 ;; esac
out=$(mktemp -d); cd "$out"
while read -r sum url; do
  [ -n "$sum" ] || continue
  curl -fsSL --retry 3 -o "${url##*/}" "$url"; echo "$sum  ${url##*/}" >> SHA256SUMS
done < "$here/files.txt"
sha256sum -c SHA256SUMS
if [ "$have" = 0 ]; then gh release upload "$tag" ./*; exit 0; fi
if [ "$kind" = test ]; then set -- --prerelease; else set --; fi
gh release create "$tag" --target "${GITHUB_SHA:?}" --title "$title" --notes-file "$here/notes.md" "$@" ./*
