install_bundle() {
  local source="$1" directory="$2"
  local bundle="${source##*/}"
  local destination="$directory/$bundle" staging
  mkdir -p "$directory"
  staging="$(mktemp -d "$directory/.puke-install.XXXXXX")"
  (
    trap 'rm -rf -- "$staging/$bundle"; rmdir "$staging" 2>/dev/null || true' EXIT
    ditto "$source" "$staging/$bundle"
    codesign --verify --deep --strict "$staging/$bundle"
    if [[ -e "$destination" || -L "$destination" ]]; then
      mv "$destination" "$staging/previous"
    fi
    if ! mv "$staging/$bundle" "$destination"; then
      if [[ -e "$staging/previous" || -L "$staging/previous" ]]; then
        mv "$staging/previous" "$destination"
      fi
      exit 1
    fi
    rm -rf -- "$staging/previous"
  )
  echo "Installed $destination"
}

