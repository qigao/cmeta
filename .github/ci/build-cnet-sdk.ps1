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
    # SIMDe's ARM64 C11 fence needs the declarations from <stdatomic.h>.
    $reedPath = Join-Path $root 'vendor/reed/module.json'
    $reed = Get-Content -LiteralPath $reedPath -Raw | ConvertFrom-Json -AsHashtable
    $reed.options.Add('cFlags', @('/FIstdatomic.h'))
    $reed | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $reedPath -Encoding utf8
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

if ($IsLinux -or $IsMacOS) {
  # Slate 0.1.21 sends the entire archive command in a response file.
  $platformsPath = Join-Path $root 'slates/Platforms.json'
  $platforms = Get-Content -LiteralPath $platformsPath -Raw | ConvertFrom-Json -AsHashtable
  foreach ($candidate in $platforms.platforms[$env:SLATE_PLATFORM].toolchains) {
    $toolchain = $platforms.toolchains[$candidate.id]
    if ($toolchain.driver -eq $env:SLATE_COMPILER) {
      $toolchain.ar = 'llvm-ar'
    }
  }
  $platforms | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $platformsPath -Encoding utf8
}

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
