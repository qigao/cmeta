$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true

if ($env:SALTS_CORE_REF -cnotmatch '^[0-9a-f]{40}$') {
  throw 'SALTS_CORE_REF must select an immutable commit'
}
$root = (Resolve-Path -LiteralPath 'build/upstream/cnet').Path
$actual = git -C $root rev-parse HEAD
if ($actual -cne $env:SALTS_CORE_REF) {
  throw "SaltsCNet v$env:SALTS_CORE_VERSION resolved to $actual instead of $env:SALTS_CORE_REF"
}

# Build the matching CNet product from its published source and preset settings.
$upstreamPreset = if ($env:SLATE_COMPILER -eq 'msvc') { 'release-msvc' }
  elseif ($env:CI_PRESET -eq 'tsan') { 'tsan' }
  else { 'release' }
$manifestPath = Join-Path $root 'slate.json'
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json -AsHashtable
$manifest.presets['cmeta-ci'] = @{ inherits = $upstreamPreset; tests = $false }
$manifest | ConvertTo-Json -Depth 32 | Set-Content -LiteralPath $manifestPath -Encoding utf8

$output = [IO.Path]::GetFullPath("build/test-sdks/$env:SDK_PROFILE")
$prefix = "$output/base-$env:SALTS_BASE_VERSION-cnet-$env:SALTS_CORE_VERSION"
$selectors = @('--root', $root, '--preset', 'cmeta-ci', '--compiler', $env:SLATE_COMPILER,
  '--platform', $env:SLATE_PLATFORM, '--build-dir', "$output/slate")
slate build @selectors
# Reused runtime files in Base and CNet manifests resolve under the same prefix.
slate fs copy-dir $env:SALTS_BASE_ROOT $prefix
slate install @selectors --components runtime,dev --prefix $prefix --targets cnet salts_crypto

$package = Get-Content -LiteralPath "$prefix/share/slate/cnet/pkg.json" -Raw | ConvertFrom-Json
if ($package.version -cne $env:SALTS_CORE_VERSION) {
  throw "Installed CNet package version differs from SALTS_CORE_VERSION=$env:SALTS_CORE_VERSION"
}
$sdk = $prefix.Replace('\', '/')
"SALTS_BASE_ROOT=$sdk" >> $env:GITHUB_ENV
"SALTSCORE_ROOT=$sdk" >> $env:GITHUB_ENV
