param(
	[string]$Indexer = "",
	[string]$Python = "",
	[string]$WorkDir = "",
	[string]$Sourcetrail = ""
)

$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "..\FindSourcetrail.ps1")
$repo = Find-SourcetrailRoot $PSScriptRoot $Sourcetrail
if (-not $Indexer) {
	$Indexer = Join-Path $repo "build\odin_indexer\SourcetrailOdinIndexer.exe"
}
if (-not (Test-Path $Indexer)) {
	throw "indexer not found: $Indexer (run plugins/odin/indexer/build.ps1 first)"
}
$Indexer = (Resolve-Path $Indexer).Path

$writerDll = Join-Path $repo "build\writer\bin\sourcetrail_writer.dll"
$indexerDll = Join-Path (Split-Path $Indexer -Parent) "sourcetrail_writer.dll"
# Refresh the copy when the writer was rebuilt: a stale writer would test the old schema.
if ((Test-Path $writerDll) -and (-not (Test-Path $indexerDll) -or
		(Get-Item $writerDll).LastWriteTime -gt (Get-Item $indexerDll).LastWriteTime)) {
	Copy-Item $writerDll $indexerDll -Force
}
if (-not (Test-Path $indexerDll)) {
	throw "sourcetrail_writer.dll not found next to the indexer"
}

if ($Python) {
	$pythonExe = $Python
	$pythonArgs = @()
}
elseif (Get-Command python -ErrorAction SilentlyContinue) {
	$pythonExe = "python"
	$pythonArgs = @()
}
else {
	$pythonExe = "py"
	$pythonArgs = @("-3")
}

if (-not $WorkDir) {
	$WorkDir = Join-Path $env:TEMP ("sourcetrail-odin-tests-" + [guid]::NewGuid().ToString("N"))
}
New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null

$checkScript = Join-Path $PSScriptRoot "check_db.py"
$fixtures = Join-Path $PSScriptRoot "fixtures"
$sample = Join-Path $repo "bin\app\user\projects\odin-sample\src"

function Invoke-Index {
	param(
		[string]$Database,
		[string[]]$Files,
		[string[]]$Extra = @(),
		[switch]$Keep
	)

	if ((Test-Path $Database) -and -not $Keep) {
		Remove-Item $Database -Force
	}
	$arguments = @("index")
	foreach ($file in $Files) {
		$arguments += "--source-file-path=$file"
	}
	$arguments += "--database-file-path=$Database"
	$arguments += $Extra

	& $Indexer @arguments
	if ($LASTEXITCODE -ne 0) {
		throw "indexer failed with exit code $LASTEXITCODE for $Database"
	}
}

function Invoke-Check {
	param([string[]]$Arguments)

	& $pythonExe @pythonArgs $checkScript @Arguments
	if ($LASTEXITCODE -ne 0) {
		throw "check failed: $($Arguments -join ' ')"
	}
}

$script:failures = 0
function Run-Test {
	param([string]$Name, [scriptblock]$Body)

	try {
		& $Body
		Write-Host "PASS $Name"
	}
	catch {
		$script:failures++
		Write-Host "FAIL $Name"
		Write-Host "     $_"
	}
}

$sampleFiles = @(
	(Join-Path $sample "main.odin"),
	(Join-Path $sample "model.odin"),
	(Join-Path (Join-Path $sample "mathx") "mathx.odin")
)

Run-Test "sample batch equals per-file indexing" {
	$batch = Join-Path $WorkDir "sample-batch.srctrldb"
	$single = Join-Path $WorkDir "sample-single.srctrldb"
	Invoke-Index $batch $sampleFiles
	if (Test-Path $single) {
		Remove-Item $single -Force
	}
	foreach ($file in $sampleFiles) {
		Invoke-Index -Database $single -Files @($file) -Keep
	}
	Invoke-Check @("compare", $batch, $single)
	Invoke-Check @(
		"check", $batch,
		"--require", "main.User,main.Color.Red,main.greet,mathx.add,mathx.mul",
		"--unsolved", "0")
}

Run-Test "locations use inclusive end columns" {
	# Sourcetrail stores inclusive ends, like the C++ and Java indexers: the
	# token `main` of `main :: proc` is 6:1-6:4, not 6:1-6:5 (`main `), and
	# a procedure's scope ends on its closing brace.
	$db = Join-Path $WorkDir "ranges.srctrldb"
	Invoke-Index $db $sampleFiles
	Invoke-Check @(
		"check", $db,
		"--range", "main.main|token|6:1-6:4",
		"--range", "main.main|scope|6:1-11:1",
		"--range", "main.Color.Red|token|9:2-9:4",
		"--range", "main.greet|scope|43:1-45:1",
		"--range", "mathx.add|token|3:1-3:3",
		"--tokens-match-names",
		"--scopes-close-braces")
}

Run-Test "member chains resolve to declared symbols" {
	$db = Join-Path $WorkDir "globals.srctrldb"
	Invoke-Index $db @((Join-Path $fixtures "globals.odin"))
	Invoke-Check @(
		"check", $db,
		"--require", "globals.g,globals.f,globals.count,globals.use_globals",
		"--forbid", "globals.g.x,globals.f.p,globals.f.p.y",
		"--require-edge", "globals.use_globals|4|globals.g",
		"--require-edge", "globals.use_globals|4|globals.f",
		"--require-edge", "globals.use_globals|4|globals.count")
}

Run-Test "unresolved references are opt-in" {
	$without = Join-Path $WorkDir "unsolved-off.srctrldb"
	$with = Join-Path $WorkDir "unsolved-on.srctrldb"
	Invoke-Index $without @((Join-Path $fixtures "unsolved.odin"))
	Invoke-Index $with @((Join-Path $fixtures "unsolved.odin")) @("--unsolved")
	Invoke-Check @("check", $without, "--unsolved", "0")
	Invoke-Check @("check", $with, "--unsolved", "1", "--min-edges", "1")
}

Run-Test "attributes, directives and foreign blocks declare symbols" {
	$db = Join-Path $WorkDir "syntax.srctrldb"
	Invoke-Index $db @((Join-Path $fixtures "syntax.odin"))
	Invoke-Check @(
		"check", $db,
		"--require", "syntax.CF,syntax.cacos,syntax.PRIVATE_CONST,syntax.forced,syntax.Generic,syntax.Generic.value,syntax.platform",
		"--forbid", "syntax.private",
		"--unsolved", "0")
}

Run-Test "proc type parameter names do not leak" {
	$db = Join-Path $WorkDir "proctypes.srctrldb"
	Invoke-Index $db @((Join-Path $fixtures "proctypes.odin")) @("--unsolved")
	Invoke-Check @(
		"check", $db,
		"--require", "proctypes.Callback,proctypes.Holder,proctypes.Holder.cmp,proctypes.Holder.swap,proctypes.make_callback",
		"--unsolved", "0")
}

Run-Test "raw strings, enum aliases and offset_of field names" {
	$db = Join-Path $WorkDir "strings-enum.srctrldb"
	Invoke-Index $db @((Join-Path $fixtures "strings_enum.odin")) @("--unsolved")
	Invoke-Check @(
		"check", $db,
		"--require", "strings_enum.Color,strings_enum.Color.Red,strings_enum.Color.Green,strings_enum.Color.Blue,strings_enum.State,strings_enum.State.first,strings_enum.State.second",
		"--forbid", "strings_enum.fake,strings_enum.phantom,strings_enum.missing_call,strings_enum.second",
		"--require-edge", "strings_enum.Color.Blue|4|strings_enum.Color.Green",
		"--unsolved", "0")
}

Run-Test "multi-line types, using fields and config keys" {
	$db = Join-Path $WorkDir "parser-edges.srctrldb"
	Invoke-Index $db @((Join-Path $fixtures "parser_edges.odin")) @("--unsolved")
	Invoke-Check @(
		"check", $db,
		"--require", "parser_edges.Header,parser_edges.Header.width,parser_edges.Header.height,parser_edges.Handler,parser_edges.MAX,parser_edges.read_header",
		"--forbid", "parser_edges.err,parser_edges.width,parser_edges.height,parser_edges.thread_local,parser_edges.PARSER_EDGES_MAX",
		"--unsolved", "0")
}

Run-Test "using fields from an external core: package" {
	$file = Join-Path (Join-Path (Join-Path $fixtures "core") "test") `
		"using_external.odin"
	$db = Join-Path $WorkDir "using-external.srctrldb"
	Invoke-Index $db @($file) @("--unsolved")
	Invoke-Check @(
		"check", $db,
		"--require", "using_external.read,image.Header",
		"--forbid", "using_external.width,using_external.height",
		"--unsolved", "0")
}

Run-Test "compiler builtins resolve without package symbols" {
	$db = Join-Path $WorkDir "builtins.srctrldb"
	Invoke-Index $db @((Join-Path $fixtures "builtins.odin")) @("--unsolved")
	Invoke-Check @(
		"check", $db,
		"--require", "builtins.Thing,builtins.Thing.value,builtins.make_things,builtins.consume,builtins.use_builtins",
		"--forbid", "builtins.make_dynamic_array,builtins.pop_front,builtins.assign_at,builtins.make_map,builtins.delete_map,builtins.map_upsert,builtins.make_multi_pointer,builtins.delete_dynamic_array",
		"--unsolved", "0")
}

Run-Test "batch indexing is deterministic" {
	$first = Join-Path $WorkDir "deterministic-a.srctrldb"
	$second = Join-Path $WorkDir "deterministic-b.srctrldb"
	Invoke-Index $first $sampleFiles
	Invoke-Index $second $sampleFiles
	Invoke-Check @("compare", $first, $second)
}

if ($script:failures -ne 0) {
	Write-Host "$script:failures test(s) failed; artifacts in $WorkDir"
	exit 1
}

Write-Host "All Odin indexer tests passed. Artifacts in $WorkDir"
