<#
.SYNOPSIS
	Download the official releases listed in deps/prebuilt.json for a
	SOURCETRAIL_DEPS=prebuilt build, check their SHA-256 and write .deps/deps.cmake.

.DESCRIPTION
	Every package of the platform (windows-x64, or "any") whose "profiles" include
	the requested profile is downloaded into .deps/_downloads, checked against the
	SHA-256 of the manifest and unpacked into .deps/windows-x64/<name>. A package
	that is already unpacked from the same URL and hash is skipped. Qt comes from
	the official Qt repository through aqtinstall, which checks the hash of every
	archive itself. The LLVM project publishes only an /MT LLVM for Windows, so the
	/MD LLVM of the desktop profile (llvm-md) is the conda-forge build of the same
	release: a list of .conda packages, each checked against its SHA-256.

	Then configure with the prebuilt presets, for example:
		cmake --preset prebuilt-embedded
		cmake --build --preset prebuilt-embedded

.PARAMETER BuildProfile
	embedded (Boost, ICU, SQLite, tinyxml, nlohmann-json), desktop (adds Qt and the
	/MD LLVM from conda-forge) or cxx-mt (embedded plus the official /MT LLVM, for the
	prebuilt-cxx-mt preset). deps.cmake points at the LLVM of the requested profile.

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
	return "$($package.version) $($package.url) $hash"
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

# The official Boost binaries build Boost.Locale with the WinAPI backend only.
# Sourcetrail needs the ICU backend (boundary analysis in utilityString.cpp), so
# rebuild just that library, from the sources the same installer ships, against
# the official ICU, and put it in place of the official static release libraries
# (/MD and /MT). b2 uses the newest installed MSVC, i.e. the one that links it.
function Build-BoostLocaleWithIcu([string]$boostDir, [string]$icuDir) {
	if (-not (Test-Path (Join-Path $icuDir 'include/unicode/uversion.h'))) { throw 'Boost.Locale needs ICU: fetch the icu package first' }
	$libDir = Get-ChildItem -Directory -Path $boostDir -Filter 'lib64-msvc-*' | Select-Object -First 1
	$stage = Join-Path $boostDir 'stage-locale-icu'
	$build = Join-Path $boostDir 'bin.v2'
	Write-Step 'boost: rebuilding Boost.Locale with the ICU backend'
	# Boost's batch files call siblings by bare name (call guess_toolset.bat), which
	# cmd refuses when NoDefaultCurrentDirectoryInExePath is set (some sandboxes and
	# hardened shells set it). Clear it for bootstrap and b2 only.
	$savedNoCwd = $env:NoDefaultCurrentDirectoryInExePath
	Remove-Item Env:\NoDefaultCurrentDirectoryInExePath -ErrorAction SilentlyContinue
	Push-Location $boostDir
	try {
		if (-not (Test-Path 'b2.exe')) {
			$bootstrap = Start-Process -FilePath cmd.exe -WorkingDirectory $boostDir -NoNewWindow -Wait -PassThru `
				-ArgumentList '/d', '/c', 'bootstrap.bat > bootstrap.log 2>&1'   # /d: skip a cmd AutoRun that may change directory.
			if ($bootstrap.ExitCode -ne 0 -or -not (Test-Path (Join-Path $boostDir 'b2.exe'))) { throw "Boost bootstrap failed, see $boostDir/bootstrap.log" }
		}
		# ICU 75+ headers need C++17 and the names are those of the official ICU zip
		# (b2 would look for sicuuc etc. for runtime-link=static).
		& (Join-Path $boostDir 'b2.exe') -d0 "-j$([Environment]::ProcessorCount)" --with-locale "--stagedir=$stage" "--build-dir=$build" `
			address-model=64 threading=multi variant=release link=static runtime-link=shared,static `
			cxxstd=17 boost.locale.icu=on boost.locale.winapi=on "-sICU_PATH=$icuDir" `
			-sICU_ICUUC_NAME=icuuc -sICU_ICUIN_NAME=icuin -sICU_ICUDT_NAME=icudt
		if ($LASTEXITCODE -ne 0) { throw 'b2 failed to build Boost.Locale with ICU' }
	} finally {
		Pop-Location
		if ($null -ne $savedNoCwd) { $env:NoDefaultCurrentDirectoryInExePath = $savedNoCwd }
	}
	foreach ($crt in @('mt', 'mt-s')) {
		$built = Get-ChildItem -Path (Join-Path $stage 'lib') -Filter "libboost_locale-vc*-$crt-x64-*.lib" | Select-Object -First 1
		if (-not $built) { throw "b2 produced no libboost_locale-*-$crt-x64 library" }
		$official = Get-ChildItem -Path $libDir.FullName -Filter "libboost_locale-vc*-$crt-x64-*.lib" | Select-Object -First 1
		Copy-Item -Force $built.FullName $official.FullName
	}
	# The ICU backend references ICU's C++ API (namespace icu_NN, mangled "@icu_");
	# the WinAPI-only library does not.
	$check = Get-ChildItem -Path $libDir.FullName -Filter 'libboost_locale-vc*-mt-x64-*.lib' | Select-Object -First 1
	$text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($check.FullName))
	if (-not $text.Contains('@icu_')) { throw 'the rebuilt Boost.Locale has no ICU backend' }
	Remove-Item -Recurse -Force $stage, $build -ErrorAction SilentlyContinue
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
	($_.profiles -contains $BuildProfile) -and
	($Only.Count -eq 0 -or $Only -contains $_.name)
})
$selected = @($matching | Where-Object { $_.name -eq 'icu' }) + @($matching | Where-Object { $_.name -ne 'icu' })

$installed = @{}
foreach ($package in $selected) {
	$destination = Join-Path $platformDir $package.name
	$stamp = Get-PackageStamp $package
	$started = Get-Date
	if (Test-Stamp $destination $stamp) {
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
		'inno-installer' {
			# The official Boost binaries are an Inno Setup installer. Run it
			# unattended into the deps directory; nothing is registered system-wide
			# except an uninstall entry for the current user.
			#
			# The installer also ships the HTML docs and tests, whose relative paths
			# reach ~200 characters. Under a deep checkout they pass MAX_PATH (260):
			# Inno Setup then aborts and rolls everything back (exit 5). So install
			# into a short staging directory, rebuild Boost.Locale there, and move
			# only what the build uses (headers, libraries with their CMake
			# packages, license) into the deps directory.
			$installer = Get-Download $package
			if (Test-Path $destination) { Remove-Item -Recurse -Force $destination }
			$staging = Join-Path ([IO.Path]::GetTempPath()) "st-$($package.name)-$PID"
			if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
			$installLog = Join-Path $DepsDir "$($package.name)-installer.log"
			Write-Step "$($package.name): installing into $staging"
			$arguments = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-', '/CURRENTUSER', "/DIR=$staging", "/LOG=$installLog")
			$process = Start-Process -FilePath $installer -ArgumentList $arguments -Wait -PassThru
			if ($process.ExitCode -ne 0) { throw "$($package.name) installer exited with $($process.ExitCode), see $installLog" }
			try {
				if ($package.name -eq 'boost') { Build-BoostLocaleWithIcu $staging (Join-Path $platformDir 'icu') }
				Write-Step "$($package.name): moving the headers and libraries into $destination"
				New-Item -ItemType Directory -Force $destination | Out-Null
				$keep = @('boost') + @(Get-ChildItem -Directory -Path $staging -Filter 'lib64-msvc-*' | ForEach-Object Name)
				foreach ($dir in $keep) {
					# robocopy moves across volumes and is not limited by MAX_PATH; exit codes below 8 are success.
					& robocopy (Join-Path $staging $dir) (Join-Path $destination $dir) /E /MOVE /NFL /NDL /NJH /NJS /NP | Out-Null
					if ($LASTEXITCODE -ge 8) { throw "robocopy failed ($LASTEXITCODE) moving $dir" }
				}
				Copy-Item (Join-Path $staging 'LICENSE_1_0.txt') $destination
				$global:LASTEXITCODE = 0
			} finally {
				Remove-Item -Recurse -Force $staging -ErrorAction SilentlyContinue
			}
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
			try { & $aqt @aqtArgs } finally { Pop-Location }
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
	Write-Step ("{0} {1}: done in {2:N0} s" -f $package.name, $package.version, ((Get-Date) - $started).TotalSeconds)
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
	if (-not (Test-Stamp $dir $stamp)) { continue }
	$p = ConvertTo-CMakePath $dir
	switch ($package.name) {
		'boost' {
			$config = Get-ChildItem -Directory -Path $dir -Filter 'lib64-msvc-*' | Select-Object -First 1
			if (-not $config) { throw "No lib64-msvc-* directory in $dir" }
			$cmakeDir = Get-ChildItem -Directory -Path (Join-Path $config.FullName 'cmake') -Filter 'Boost-*' | Select-Object -First 1
			$lines += "set(Boost_DIR `"$(ConvertTo-CMakePath $cmakeDir.FullName)`")"
			$lines += "set(Boost_ROOT `"$p`")"
			# lib64-msvc-14.3 holds vc143 libraries; MSVC 14.x is binary compatible,
			# so let a newer compiler (vc145, VS 2026) use them.
			$lines += "set(Boost_COMPILER `"vc$($config.Name -replace '^lib64-msvc-(\d+)\.(\d+)$', '$1$2')`")"
		}
		'icu' { $lines += "set(ICU_ROOT `"$p`")" }
		'sqlite' {
			$lines += "set(SOURCETRAIL_SQLITE_AMALGAMATION_DIR `"$p`")"
			$lines += "set(SOURCETRAIL_SQLITE_VERSION `"$($package.version)`")"
		}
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
