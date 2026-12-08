# The Odin plugin builds against a Sourcetrail checkout: the writer (src/writer)
# and the sample projects live there. As a submodule of Sourcetrail
# (plugins/odin), the checkout is found by walking up; on its own, pass
# -Sourcetrail <path> or set SOURCETRAIL_ROOT.
function Find-SourcetrailRoot([string]$Start, [string]$Given) {
	if ($Given) { return (Resolve-Path $Given).Path }
	if ($env:SOURCETRAIL_ROOT) { return (Resolve-Path $env:SOURCETRAIL_ROOT).Path }
	$dir = $Start
	while ($dir) {
		if (Test-Path (Join-Path $dir "src\writer\CMakeLists.txt")) { return $dir }
		$parent = Split-Path $dir -Parent
		if (-not $parent -or $parent -eq $dir) { break }
		$dir = $parent
	}
	throw "No Sourcetrail checkout above $Start. Pass -Sourcetrail <path> or set SOURCETRAIL_ROOT."
}
