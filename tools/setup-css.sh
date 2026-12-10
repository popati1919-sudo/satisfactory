#!/usr/bin/env bash
set -euo pipefail
if [[ -n "${CSS_ENGINE_ROOT:-}" ]]; then
  ue="$CSS_ENGINE_ROOT"
else
  : "${GH_TOKEN:?CSS_ENGINE_TOKEN must grant read access to the private official engine repository}"
  : "${RUNNER_TOOL_CACHE:?}"
  [[ "$ENGINE_TAG" =~ ^5\.6\.1-css-[0-9]+$ ]] || { echo "Invalid engine tag"; exit 1; }
  ue="$RUNNER_TOOL_CACHE/factory-crisis-engine/$ENGINE_TAG"
  if [[ ! -f "$ue/.fc-installed" ]]; then
    mkdir -p "$ue"
    parts="$(mktemp -d "$FC_WORK/css.XXXXXX")"
    gh release download "$ENGINE_TAG" --repo satisfactorymodding/UnrealEngine --pattern 'UnrealEngine-CSS-Editor-Linux.tar.zst.*' --dir "$parts"
    cat "$parts"/UnrealEngine-CSS-Editor-Linux.tar.zst.* | zstd -d | tar -xf - -C "$ue"
    test -x "$ue/Engine/Build/BatchFiles/RunUAT.sh"
    "$ue/Engine/Binaries/Linux/UnrealVersionSelector" -register
    touch "$ue/.fc-installed"
    rm -rf -- "$parts"
  fi
fi
test -x "$ue/Engine/Build/BatchFiles/RunUAT.sh"
echo "UE_DIR=$ue" >> "$GITHUB_ENV"
