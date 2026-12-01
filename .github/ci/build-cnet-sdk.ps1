$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true

if ($env:SALTS_CORE_REF -cnotmatch '^[0-9a-f]{40}$') {
  throw 'SALTS_CORE_REF must select an immutable commit'
}
$root = (Resolve-Path -LiteralPath 'build/upstream/core').Path
$actual = git -C $root rev-parse HEAD
if ($actual -cne $env:SALTS_CORE_REF) {
  throw "SaltsCNet v$env:SALTS_CORE_VERSION resolved to $actual instead of $env:SALTS_CORE_REF"
}

# Add the parent CI's compiler settings to the pinned checkout's release graph.
$preset = @{inherits = 'release'}
if ($env:SLATE_COMPILER -eq 'msvc') {
  $preset.vsDevCmd = '${envPath:VSDEVCMD_BAT}'
  $preset.options = @{cFlags = @('/experimental:c11atomics'); runtimeLib = 'dynamic'}
  if ($env:SLATE_PLATFORM -eq 'windows-arm64') {
    $preset.options.optimization = 'none'
  }
}
if ($env:CI_PRESET -eq 'tsan') {
  $preset.config = 'tsan'
  $preset.flags = @('-fno-omit-frame-pointer')
  $preset.options = @{debugInfo = 'minimal'; sanitizers = 'thread'}
}
$manifestPath = Join-Path $root 'slate.json'
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json -AsHashtable
$manifest.presets.Add('cmeta-ci', $preset)
$manifest | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $manifestPath -Encoding utf8

$output = "$root/build/slate-ci"
slate build --root $root --preset cmeta-ci --compiler $env:SLATE_COMPILER `
  --platform $env:SLATE_PLATFORM --build-dir $output

# The test SDK uses the libraries staged by the upstream graph and its public headers.
slate fs copy-dir "$root/cnet/include" "$output/include"
slate fs copy-dir "$root/crypto/include" "$output/include"
"SALTSCORE_ROOT=$($output.Replace('\', '/'))" >> $env:GITHUB_ENV
if ($IsWindows) {
  "$output/bin" >> $env:GITHUB_PATH
} elseif ($IsLinux) {
  "LD_LIBRARY_PATH=$output/lib" >> $env:GITHUB_ENV
} elseif ($IsMacOS) {
  "DYLD_LIBRARY_PATH=$output/lib" >> $env:GITHUB_ENV
}
