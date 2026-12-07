<#
.SYNOPSIS
	Download the official releases listed in deps/prebuilt.json for a
	SOURCETRAIL_DEPS=prebuilt build, check their SHA-256 and write .deps/deps.cmake.

.DESCRIPTION
	Every package of the platform (windows-x64, or "any") whose "profiles" include
	the requested profile is downloaded into .deps/_downloads, checked against the
	SHA-256 of the manifest and unpacked into .deps/windows-x64/<name>. A package
	that is already unpacked from the same URL and hash is skipped. Boost is built
	from its official source release with b2 (Boost.Locale against the ICU entry).
	Qt comes from the official Qt repository through aqtinstall, which checks the
	hash of every archive itself. The LLVM project publishes only an /MT LLVM for
	Windows, so the /MD LLVM of the desktop profile (llvm-md) is the conda-forge
	build of the same release: a list of .conda packages, each checked against its
	SHA-256. The official Odin compiler only builds the native Odin indexer.

	Then configure with the prebuilt presets, for example:
		cmake --preset prebuilt-embedded
		cmake --build --preset prebuilt-embedded

.PARAMETER BuildProfile
	embedded (Boost, ICU, SQLite, tinyxml, nlohmann-json), desktop (adds Qt and the
	/MD LLVM from conda-forge) or cxx-mt (embedded plus the official /MT LLVM, for the
	prebuilt-cxx-mt preset). deps.cmake points at the LLVM of the requested profile.

.PARAMETER Tests
	Also fetch the tests profile: googletest and Catch2, built from their official
	source releases, for -DBUILD_UNIT_TESTS_PACKAGE=ON (with -Profile desktop).

.PARAMETER Only
	Restrict the run to these package names (e.g. -Only qt,llvm-md).

.PARAMETER DepsDir
	Where to put everything. Defaults to <repo>/.deps.

.PARAMETER LlvmVersion
	Take the LLVM entry of deps/prebuilt.json with this version instead of the
	one marked "default", when the manifest lists several (e.g. -LlvmVersion 22.1.8).

.PARAMETER LlvmDir
	Use this LLVM/Clang tree instead of the manifest's: its lib/cmake/llvm (or
	share/llvm) and lib/cmake/clang go into deps.cmake. For example the /MD package
	that the vcpkg overlay port builds (vcpkg-overlay-ports/llvm).

.PARAMETER LlvmCrt
	The CRT of -LlvmDir: MD (default) or MT.
#>
[CmdletBinding()]
param(
	[ValidateSet('embedded', 'desktop', 'cxx-mt')]
	[Alias('Profile')]
	[string]$BuildProfile = 'embedded',
	[switch]$Tests,
	[string[]]$Only = @(),
	[string]$DepsDir = '',
	[string]$LlvmVersion = '',
	[string]$LlvmDir = '',
	[ValidateSet('MD', 'MT')]
	[string]$LlvmCrt = 'MD'
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest is very slow with the progress bar on PowerShell 5.1.
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $DepsDir) { $DepsDir = Join-Path $repoRoot '.deps' }
$platform = 'windows-x64'
$aqtVersion = '3.3.0'

$manifest = Get-Content -Raw (Join-Path $repoRoot 'deps\prebuilt.json') | ConvertFrom-Json
$downloads = Join-Path $DepsDir '_downloads'
$platformDir = Join-Path $DepsDir $platform
New-Item -ItemType Directory -Force $downloads, $platformDir | Out-Null

function Write-Step([string]$text) { Write-Host "-- $text" }

function Get-Sha256([string]$path) {
	(Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash.ToLowerInvariant()
}

function Get-Download($package) {
	$fileName = [IO.Path]::GetFileName(([Uri]$package.url).AbsolutePath)
	$target = Join-Path $downloads $fileName
	if ((Test-Path $target) -and ((Get-Sha256 $target) -eq $package.sha256)) {
		Write-Step "$($package.name): $fileName already downloaded"
		return $target
	}
	Write-Step "$($package.name): downloading $($package.url)"
	$partial = "$target.part"
	# curl.exe ships with Windows 10+ and follows SourceForge's redirects reliably.
	& curl.exe -fsSL --retry 3 -o $partial $package.url
	if ($LASTEXITCODE -ne 0) { throw "Download failed: $($package.url)" }
	$actual = Get-Sha256 $partial
	if ($actual -ne $package.sha256) {
		Remove-Item -Force $partial
		throw "SHA-256 mismatch for $fileName`n  expected $($package.sha256)`n  actual   $actual"
	}
	Move-Item -Force $partial $target
	return $target
}

function Expand-Package([string]$archive, [string]$destination, [string]$strip) {
	$staging = "$destination.staging"
	if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
	New-Item -ItemType Directory -Force $staging | Out-Null
	# cmake -E tar reads zip, tar.gz and tar.xz (System32\tar.exe has no xz filter).
	Push-Location $staging
	try { & cmake -E tar xf $archive } finally { Pop-Location }
	if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $archive" }
	$root = $staging
	if ($strip) { $root = Join-Path $staging $strip }
	if (-not (Test-Path $root)) { throw "'$strip' not found in $archive" }
	if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
	Move-Item $root $destination
	if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
}

function Test-Stamp([string]$destination, [string]$stamp) {
	$stampFile = Join-Path $destination '.sourcetrail-prebuilt'
	(Test-Path $stampFile) -and ((Get-Content -Raw $stampFile).Trim() -eq $stamp.Trim())
}

function Set-Stamp([string]$destination, [string]$stamp) {
	Set-Content -Encoding ascii -LiteralPath (Join-Path $destination '.sourcetrail-prebuilt') -Value $stamp
}

# What identifies an unpacked package: its version, URL and hash (every hash of a
# conda package list).
function Get-PackageStamp($package) {
	$hash = $package.sha256
	if ($package.kind -eq 'conda') { $hash = (@($package.conda_packages) | ForEach-Object { $_.sha256 }) -join ',' }
	$stamp = "$($package.version) $($package.url) $hash"
	if ($package.kind -eq 'boost-source') { $stamp += " crt=$((Get-BoostCrts) -join ',')" }
	return $stamp
}

# The CRTs Boost is built for: shared (/MD) always, static (/MT) only for the
# cxx-mt profile, whose CLI and indexer link it. b2 takes about half the time
# for one CRT.
function Get-BoostCrts {
	if ($BuildProfile -eq 'cxx-mt') { return @('md', 'mt') }
	return @('md')
}

# A package is up to date when its stamp matches. A Boost built for both CRTs
# also serves the profiles that need only /MD.
function Test-PackageStamp($package, [string]$destination) {
	$stamp = Get-PackageStamp $package
	if (Test-Stamp $destination $stamp) { return $true }
	if ($package.kind -eq 'boost-source') {
		return (Test-Stamp $destination (($stamp -replace ' crt=[a-z,]+$', '') + ' crt=md,mt'))
	}
	return $false
}

# A conda package (.conda) is a zip holding pkg-*.tar.zst (the files) and
# info-*.tar.zst (metadata). Unpack the files of every package of the list into one
# prefix, as conda would, and keep its "root" (Library on Windows).
function Expand-CondaPackages($package, [string]$destination) {
	$staging = "$destination.staging"
	if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
	$prefix = Join-Path $staging 'prefix'
	New-Item -ItemType Directory -Force $prefix | Out-Null
	foreach ($conda in @($package.conda_packages)) {
		$archive = Get-Download ([pscustomobject]@{ name = $package.name; url = "$($package.url)/$($conda.file)"; sha256 = $conda.sha256 })
		$outer = Join-Path $staging ([IO.Path]::GetFileNameWithoutExtension($conda.file))
		New-Item -ItemType Directory -Force $outer | Out-Null
		Push-Location $outer
		try { & cmake -E tar xf $archive } finally { Pop-Location }
		if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $archive" }
		$payload = @(Get-ChildItem -Path $outer -Filter 'pkg-*.tar.zst')
		if ($payload.Count -ne 1) { throw "No pkg-*.tar.zst in $($conda.file)" }
		Push-Location $prefix
		try { & cmake -E tar xf $payload[0].FullName } finally { Pop-Location }
		if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $($payload[0].FullName)" }
		Remove-Item -Recurse -Force $outer
	}
	$root = $prefix
	if ($package.root) { $root = Join-Path $prefix $package.root }
	if (-not (Test-Path $root)) { throw "'$($package.root)' not found in the conda packages of $($package.name)" }
	if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
	Move-Item $root $destination
	Remove-Item -Recurse -Force $staging
}

function Get-Aqt {
	$venv = Join-Path $DepsDir '_venv'
	$aqt = Join-Path $venv 'Scripts\aqt.exe'
	if (-not (Test-Path $aqt)) {
		Write-Step "installing aqtinstall $aqtVersion into $venv"
		& python -m venv $venv
		if ($LASTEXITCODE -ne 0) { throw 'python -m venv failed (Python 3 is needed for aqtinstall)' }
		& (Join-Path $venv 'Scripts\python.exe') -m pip install --quiet --disable-pip-version-check "aqtinstall==$aqtVersion"
		if ($LASTEXITCODE -ne 0) { throw 'pip install aqtinstall failed' }
	}
	return $aqt
}

# Boost publishes no MSVC binaries with the ICU backend of Boost.Locale, which
# Sourcetrail needs (boundary analysis in utilityString.cpp). So build the
# official source release with b2: only the libraries Sourcetrail links, static,
# for /MD, and also /MT for the cxx-mt profile (Get-BoostCrts), against the ICU entry, with the newest installed
# MSVC (the one that links them). fetch-prebuilt.sh does the same on Linux.
#
# The sources are unpacked and built in a short directory under %TEMP%: b2's
# object paths are long, and a deep checkout would pass MAX_PATH (260). b2
# stages the libraries and their CMake packages into the source root, next to
# the boost/ headers, and robocopy moves both into the deps directory. "b2
# install" would copy the 16,000 headers one by one: 8 minutes more on Windows.
function Build-Boost([string]$archive, [string]$destination, [string]$icuDir) {
	if (-not (Test-Path (Join-Path $icuDir 'include/unicode/uversion.h'))) { throw 'Boost.Locale needs ICU: fetch the icu package first' }
	$crts = Get-BoostCrts
	$runtimeLink = (@($crts | ForEach-Object { @{ md = 'shared'; mt = 'static' }[$_] })) -join ','
	$localeTags = @($crts | ForEach-Object { @{ md = 'mt'; mt = 'mt-s' }[$_] })
	$staging = Join-Path ([IO.Path]::GetTempPath()) "st-boost-$PID"
	if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
	New-Item -ItemType Directory -Force $staging | Out-Null
	if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
	# Boost's batch files call siblings by bare name (call guess_toolset.bat), which
	# cmd refuses when NoDefaultCurrentDirectoryInExePath is set (some sandboxes and
	# hardened shells set it). Clear it for bootstrap and b2 only.
	$savedNoCwd = $env:NoDefaultCurrentDirectoryInExePath
	Remove-Item Env:\NoDefaultCurrentDirectoryInExePath -ErrorAction SilentlyContinue
	try {
		Write-Step "boost: unpacking the sources into $staging"
		Push-Location $staging
		try { & cmake -E tar xf $archive } finally { Pop-Location }
		if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $archive" }
		$sourceDir = (Get-ChildItem -Directory -Path $staging | Select-Object -First 1).FullName
		Write-Step 'boost: building date_time, filesystem, locale (ICU), program_options and system with b2'
		$bootstrap = Start-Process -FilePath cmd.exe -WorkingDirectory $sourceDir -NoNewWindow -Wait -PassThru `
			-ArgumentList '/d', '/c', 'bootstrap.bat > bootstrap.log 2>&1'   # /d: skip a cmd AutoRun that may change directory.
		if ($bootstrap.ExitCode -ne 0 -or -not (Test-Path (Join-Path $sourceDir 'b2.exe'))) {
			Copy-Item -Force (Join-Path $sourceDir 'bootstrap.log') (Join-Path $DepsDir 'boost-bootstrap.log') -ErrorAction SilentlyContinue
			throw "Boost bootstrap failed, see $DepsDir/boost-bootstrap.log"
		}
		# ICU 75+ headers need C++17, or b2's has_icu check fails and Boost.Locale is
		# silently built without ICU. The ICU names are those of the official ICU zip
		# (b2 would look for sicuuc etc. for runtime-link=static).
		Push-Location $sourceDir
		try {
			& (Join-Path $sourceDir 'b2.exe') -d0 "-j$([Environment]::ProcessorCount)" "--stagedir=$sourceDir" "--build-dir=$staging\b" `
				--with-date_time --with-filesystem --with-locale --with-program_options --with-system `
				address-model=64 threading=multi variant=release link=static "runtime-link=$runtimeLink" `
				cxxstd=17 boost.locale.icu=on boost.locale.winapi=on "-sICU_PATH=$icuDir" `
				-sICU_ICUUC_NAME=icuuc -sICU_ICUIN_NAME=icuin -sICU_ICUDT_NAME=icudt stage
			if ($LASTEXITCODE -ne 0) { throw 'b2 failed to build Boost' }
		} finally { Pop-Location }
		Write-Step "boost: moving the headers and libraries into $destination"
		# The CMake packages find the headers at lib/cmake/../../boost, so keep
		# boost/ and lib/ side by side. robocopy is not limited by MAX_PATH and
		# copies with several threads; exit codes below 8 are success.
		foreach ($dir in @('boost', 'lib')) {
			& robocopy (Join-Path $sourceDir $dir) (Join-Path $destination $dir) /E /MOVE /MT:16 /NFL /NDL /NJH /NJS /NP | Out-Null
			if ($LASTEXITCODE -ge 8) { throw "robocopy failed ($LASTEXITCODE) moving $dir" }
		}
		$global:LASTEXITCODE = 0
		Copy-Item (Join-Path $sourceDir 'LICENSE_1_0.txt') $destination
	} finally {
		if ($null -ne $savedNoCwd) { $env:NoDefaultCurrentDirectoryInExePath = $savedNoCwd }
		Remove-Item -Recurse -Force $staging -ErrorAction SilentlyContinue
	}
	# The ICU backend references ICU's C++ API (namespace icu_NN, mangled "@icu_");
	# a WinAPI-only Boost.Locale does not.
	foreach ($crt in $localeTags) {
		$built = Get-ChildItem -Path (Join-Path $destination 'lib') -Filter "libboost_locale-vc*-$crt-x64-*.lib" | Select-Object -First 1
		if (-not $built) { throw "b2 produced no libboost_locale-*-$crt-x64 library" }
		$text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($built.FullName))
		if (-not $text.Contains('@icu_')) { throw "$($built.Name) has no ICU backend" }
	}
}

# A small CMake project (googletest, Catch2): configure, build and install it
# into the deps directory, Release, /MD, with Ninja (Developer PowerShell).
function Build-CMakePackage($package, [string]$archive, [string]$destination) {
	$staging = Join-Path ([IO.Path]::GetTempPath()) "st-$($package.name)-$PID"
	if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
	New-Item -ItemType Directory -Force $staging | Out-Null
	if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
	try {
		Write-Step "$($package.name): unpacking and building into $destination"
		Push-Location $staging
		try { & cmake -E tar xf $archive } finally { Pop-Location }
		if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $archive" }
		$source = Join-Path $staging $package.strip
		$build = Join-Path $staging 'b'
		# Ninja needs the compiler on PATH (Developer PowerShell); elsewhere, such as
		# a CI runner, CMake's default Visual Studio generator finds MSVC itself.
		$generator = @()
		if ((Get-Command ninja -ErrorAction SilentlyContinue) -and (Get-Command cl -ErrorAction SilentlyContinue)) { $generator = @('-G', 'Ninja') }
		$cmakeArgs = @('-S', $source, '-B', $build) + $generator + @('-DCMAKE_BUILD_TYPE=Release',
			'-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL', "-DCMAKE_INSTALL_PREFIX=$destination") + @($package.cmake_args)
		# CMake warns on stderr; judge it by its exit code (see the aqt step).
		$ErrorActionPreference = 'Continue'
		$out = & cmake @cmakeArgs 2>&1 | ForEach-Object { "$_" }
		if ($LASTEXITCODE -ne 0) { $out; throw "Configuring $($package.name) failed" }
		$out = & cmake --build $build --config Release --target install 2>&1 | ForEach-Object { "$_" }
		if ($LASTEXITCODE -ne 0) { $out; throw "Building $($package.name) failed" }
	} finally {
		$ErrorActionPreference = 'Stop'
		Remove-Item -Recurse -Force $staging -ErrorAction SilentlyContinue
	}
}

# ICU goes first: Boost.Locale is rebuilt against it.
# A package may have several entries for one platform (LLVM versions): keep
# the one -LlvmVersion names, else the one marked "default", else the only one.
function Select-ManifestEntries($packages) {
	$result = @()
	foreach ($group in ($packages | Group-Object { "$($_.name)|$($_.platform)" })) {
		$entries = @($group.Group)
		if ($entries.Count -eq 1) { $result += $entries[0]; continue }
		$wanted = $null
		if ($LlvmVersion -and $entries[0].name -eq 'llvm') { $wanted = @($entries | Where-Object { $_.version -eq $LlvmVersion }) | Select-Object -First 1 }
		if (-not $wanted) { $wanted = @($entries | Where-Object { $_.default -eq $true }) | Select-Object -First 1 }
		if (-not $wanted) { throw "Several '$($entries[0].name)' entries for $($entries[0].platform) and none is the default" }
		$result += $wanted
	}
	return $result
}
$manifestPackages = Select-ManifestEntries @($manifest.packages | Where-Object { $_.platform -eq $platform -or $_.platform -eq 'any' })
if ($LlvmVersion -and -not ($manifestPackages | Where-Object { $_.name -eq 'llvm' -and $_.version -eq $LlvmVersion })) {
	throw "deps/prebuilt.json has no LLVM $LlvmVersion for $platform"
}

$matching = @($manifestPackages | Where-Object {
	($_.platform -eq $platform -or $_.platform -eq 'any') -and
	(($_.profiles -contains $BuildProfile) -or ($Tests -and $_.profiles -contains 'tests')) -and
	($Only.Count -eq 0 -or $Only -contains $_.name)
})
$selected = @($matching | Where-Object { $_.name -eq 'icu' }) + @($matching | Where-Object { $_.name -ne 'icu' })

$installed = @{}
foreach ($package in $selected) {
	$destination = Join-Path $platformDir $package.name
	$stamp = Get-PackageStamp $package
	$started = Get-Date
	if (Test-PackageStamp $package $destination) {
		Write-Step "$($package.name) $($package.version): up to date"
		$installed[$package.name] = $package
		continue
	}

	switch ($package.kind) {
		{ $_ -in 'zip', 'tar.gz', 'tar.xz' } {
			$archive = Get-Download $package
			Write-Step "$($package.name): unpacking into $destination"
			Expand-Package $archive $destination $package.strip
		}
		'file' {
			$file = Get-Download $package
			$target = Join-Path $destination $package.dest
			New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
			Copy-Item -Force $file $target
		}
		'cmake-source' {
			$archive = Get-Download $package
			Build-CMakePackage $package $archive $destination
		}
		'boost-source' {
			$archive = Get-Download $package
			Build-Boost $archive $destination (Join-Path $platformDir 'icu')
		}
		'aqt' {
			$aqt = Get-Aqt
			$spec = $package.aqt
			Write-Step "qt: aqt install-qt $($spec.host) $($spec.target) $($package.version) $($spec.arch)"
			if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
			$aqtArgs = @('install-qt', $spec.host, $spec.target, $package.version, $spec.arch, '--outputdir', $destination)
			if ($spec.archives) { $aqtArgs += @('--archives') + $spec.archives }
			if ($spec.modules) { $aqtArgs += @('--modules') + $spec.modules }
			Push-Location $DepsDir   # aqt writes aqtinstall.log into the current directory.
			# aqt logs to stderr. When the caller redirects the script's output, Windows
			# PowerShell 5.1 turns each stderr line into an error, which 'Stop' would make
			# fatal: judge aqt by its exit code alone.
			$savedPreference = $ErrorActionPreference
			$ErrorActionPreference = 'Continue'
			try { & $aqt @aqtArgs 2>&1 | ForEach-Object { "$_" } } finally { $ErrorActionPreference = $savedPreference; Pop-Location }
			if ($LASTEXITCODE -ne 0) { throw 'aqt install-qt failed' }
		}
		'conda' {
			Write-Step "$($package.name): unpacking $(@($package.conda_packages).Count) conda-forge packages into $destination"
			Expand-CondaPackages $package $destination
		}
		default { throw "Unknown package kind '$($package.kind)' for $($package.name)" }
	}
	Set-Stamp $destination $stamp
	$installed[$package.name] = $package
	Write-Step ("{0} {1}: done in {2:F0} s" -f $package.name, $package.version, ((Get-Date) - $started).TotalSeconds)
}

# Write .deps/deps.cmake from everything that is present, not only what this run
# fetched, so "-Only qt" keeps the embedded entries.
function ConvertTo-CMakePath([string]$path) { $path.Replace('\', '/') }

$lines = @(
	'# Generated by scripts/deps/fetch-prebuilt.ps1 from deps/prebuilt.json. Do not edit.',
	"set(SOURCETRAIL_PREBUILT_PLATFORM `"$platform`")"
)
foreach ($package in $manifestPackages) {
	$dir = Join-Path $platformDir $package.name
	$stamp = Get-PackageStamp $package
	if (-not (Test-PackageStamp $package $dir)) { continue }
	$p = ConvertTo-CMakePath $dir
	switch ($package.name) {
		'boost' {
			$cmakeDir = Get-ChildItem -Directory -Path (Join-Path $dir 'lib/cmake') -Filter 'Boost-*' | Select-Object -First 1
			if (-not $cmakeDir) { throw "No lib/cmake/Boost-* directory in $dir" }
			$lines += "set(Boost_DIR `"$(ConvertTo-CMakePath $cmakeDir.FullName)`")"
			$lines += "set(Boost_ROOT `"$p`")"
			# The libraries carry the toolset of the MSVC that built them (vc145 for
			# VS 2026); MSVC 14.x is binary compatible, so let another 14.x link them.
			$locale = Get-ChildItem -Path (Join-Path $dir 'lib') -Filter 'libboost_locale-vc*.lib' | Select-Object -First 1
			$lines += "set(Boost_COMPILER `"$($locale.Name -replace '^libboost_locale-(vc\d+)-.*$', '$1')`")"
		}
		'icu' { $lines += "set(ICU_ROOT `"$p`")" }
		'sqlite' {
			$lines += "set(SOURCETRAIL_SQLITE_AMALGAMATION_DIR `"$p`")"
			$lines += "set(SOURCETRAIL_SQLITE_VERSION `"$($package.version)`")"
		}
		'odin' { $lines += "set(SOURCETRAIL_ODIN_COMPILER `"$p/odin.exe`")" }
		{ $_ -in 'googletest', 'catch2' } { $lines += "list(APPEND CMAKE_PREFIX_PATH `"$p`")" }
		'tinyxml' { $lines += "set(SOURCETRAIL_TINYXML_SOURCE_DIR `"$p`")" }
		'nlohmann-json' { $lines += "set(SOURCETRAIL_NLOHMANN_JSON_INCLUDE_DIR `"$p/include`")" }
		'qt' {
			$qtPrefix = Get-ChildItem -Directory -Path (Join-Path $dir $package.version) | Select-Object -First 1
			$lines += "list(APPEND CMAKE_PREFIX_PATH `"$(ConvertTo-CMakePath $qtPrefix.FullName)`")"
		}
		{ $_ -in 'llvm', 'llvm-md' } {
			# Both LLVMs may be unpacked (desktop: /MD, cxx-mt: /MT); use the one of
			# the requested profile.
			if ($package.profiles -notcontains $BuildProfile) { continue }
			$lines += "set(LLVM_DIR `"$p/lib/cmake/llvm`")"
			$lines += "set(Clang_DIR `"$p/lib/cmake/clang`")"
			# "MT ..." or "MD ..." in the manifest: llvm.cmake refuses to mix CRTs.
			$lines += "set(SOURCETRAIL_LLVM_CRT `"$(($package.crt -split ' ')[0])`")"
			if ($package.runtime_dlls) {
				# zlib and zstd, which the conda-forge LLVM links as DLLs, and where
				# its CMake package finds their import libraries.
				$dlls = @($package.runtime_dlls | ForEach-Object { "$p/$_" }) -join ';'
				$lines += "set(SOURCETRAIL_LLVM_RUNTIME_DLLS `"$dlls`")"
				$lines += "list(APPEND CMAKE_PREFIX_PATH `"$p`")"
			}
		}
	}
}
if ($LlvmDir) {
	$llvm = ConvertTo-CMakePath (Resolve-Path $LlvmDir).Path
	if (-not (Test-Path "$llvm/lib/cmake/clang/ClangConfig.cmake")) { throw "No lib/cmake/clang/ClangConfig.cmake in $LlvmDir" }
	# Later assignments win: these replace the official release's entries.
	# The official layout has lib/cmake/llvm; a vcpkg package has share/llvm.
	$llvmConfigDir = "$llvm/lib/cmake/llvm"
	if (-not (Test-Path "$llvmConfigDir/LLVMConfig.cmake")) { $llvmConfigDir = "$llvm/share/llvm" }
	$lines += "# -LlvmDir"
	$lines += "set(LLVM_DIR `"$llvmConfigDir`")"
	$lines += "set(Clang_DIR `"$llvm/lib/cmake/clang`")"
	$lines += "set(SOURCETRAIL_LLVM_CRT `"$LlvmCrt`")"
	$lines += "unset(SOURCETRAIL_LLVM_RUNTIME_DLLS)"
}
$depsFile = Join-Path $DepsDir 'deps.cmake'
Set-Content -Encoding ascii -LiteralPath $depsFile -Value $lines
Write-Step "wrote $depsFile"
