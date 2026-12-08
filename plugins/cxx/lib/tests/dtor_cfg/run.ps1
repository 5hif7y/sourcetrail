param(
	# A sourcetrail_cli.exe built with BUILD_CXX_LANGUAGE_PACKAGE=ON.
	[Parameter(Mandatory = $true)][string]$Cli,
	[string]$WorkDir = ""
)

$ErrorActionPreference = "Stop"

if (-not $WorkDir) {
	$WorkDir = Join-Path $env:TEMP ("sourcetrail-dtor-cfg-" + [guid]::NewGuid().ToString("N"))
}
New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null
Copy-Item (Join-Path $PSScriptRoot "dtor_cfg.srctrlprj") $WorkDir -Force
Copy-Item (Join-Path $PSScriptRoot "src") $WorkDir -Recurse -Force

$project = Join-Path $WorkDir "dtor_cfg.srctrlprj"
& $Cli --refresh=all $project
Write-Host "sourcetrail_cli exit code: $LASTEXITCODE"

$python = if (Get-Command python -ErrorAction SilentlyContinue) { "python" } else { "py" }
& $python (Join-Path $PSScriptRoot "check.py") (Join-Path $WorkDir "dtor_cfg.srctrldb")
exit $LASTEXITCODE
