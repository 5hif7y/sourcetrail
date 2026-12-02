#!/usr/bin/env bash
# Download the official releases listed in deps/prebuilt.json for a
# SOURCETRAIL_DEPS=prebuilt build, check their SHA-256 and write .deps/deps.cmake.
#
# Usage: scripts/deps/fetch-prebuilt.sh [--profile embedded|desktop] [--only name,name] [--deps-dir DIR]
#                                       [--llvm-version X.Y.Z]
#
# Every package of the platform (linux-x64, or "any") whose "profiles" include the
# requested profile is downloaded into .deps/_downloads, checked against the
# manifest's SHA-256 and unpacked into .deps/linux-x64/<name>. A package already
# unpacked from the same URL and hash is skipped. Boost publishes no Linux
# binaries, so its official source release is built here with b2 (only the
# libraries Sourcetrail links, Boost.Locale against the ICU entry). Qt comes from
# the official Qt repository through aqtinstall, which checks every archive's hash.
#
# Needs: curl, python3 (manifest parsing, aqtinstall), cmake (unpacking), a C++
# compiler (Boost).
set -euo pipefail
# Let failures inside $(...) stop the script too (download runs in one).
shopt -s inherit_errexit

profile=embedded
only=""
llvm_version=""
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
deps_dir="$repo_root/.deps"
aqt_version=3.3.0

while [[ $# -gt 0 ]]; do
	case "$1" in
		--profile) profile="$2"; shift 2 ;;
		--only) only="$2"; shift 2 ;;
		--deps-dir) deps_dir="$2"; shift 2 ;;
		--llvm-version) llvm_version="$2"; shift 2 ;;
		-h|--help) sed -n '2,16p' "$0"; exit 0 ;;
		*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done
case "$profile" in embedded|desktop) ;; *) echo "--profile must be embedded or desktop" >&2; exit 2 ;; esac

case "$(uname -s)-$(uname -m)" in
	Linux-x86_64) platform=linux-x64 ;;
	*) echo "fetch-prebuilt.sh: no prebuilt entries for $(uname -s)-$(uname -m) yet" >&2; exit 1 ;;
esac

downloads="$deps_dir/_downloads"
platform_dir="$deps_dir/$platform"
mkdir -p "$downloads" "$platform_dir"
manifest="$repo_root/deps/prebuilt.json"

step() { echo "-- $*"; }

# Print one tab-separated line per selected package:
# name version kind url sha256 strip dest aqt-host aqt-target aqt-arch aqt-archives aqt-modules
select_packages() {
	python3 - "$manifest" "$platform" "$1" "$2" "$llvm_version" <<'PY'
import json, sys
manifest, platform, profile, only, llvm_version = sys.argv[1:6]
names = [n for n in only.split(',') if n]
packages = [p for p in json.load(open(manifest))['packages'] if p['platform'] in (platform, 'any')]
# Several entries of one package (LLVM versions): --llvm-version, else "default".
chosen = {}
for p in packages:
    chosen.setdefault(p['name'], []).append(p)
if llvm_version and not any(e['version'] == llvm_version for e in chosen.get('llvm', [])):
    sys.exit(f"deps/prebuilt.json has no LLVM {llvm_version} for {platform}")
selected = []
for name, entries in chosen.items():
    if len(entries) == 1:
        selected.append(entries[0]); continue
    pick = [e for e in entries if name == 'llvm' and llvm_version and e['version'] == llvm_version]         or [e for e in entries if e.get('default')]
    if not pick:
        sys.exit(f"no {name} entry for {platform} matches")
    selected.append(pick[0])
# ICU first: Boost.Locale is built against it.
for p in sorted(selected, key=lambda p: p['name'] != 'icu'):
    if profile and profile not in p['profiles']:
        continue
    if names and p['name'] not in names:
        continue
    aqt = p.get('aqt') or {}
    print('\t'.join([p['name'], p['version'], p['kind'], p['url'], p.get('sha256') or '-',
                     p.get('strip') or '-', p.get('dest') or '-',
                     aqt.get('host', '-'), aqt.get('target', '-'), aqt.get('arch', '-'),
                     ','.join(aqt.get('archives', [])) or '-', ','.join(aqt.get('modules', [])) or '-']))
PY
}

sha256_of() { sha256sum "$1" | cut -d' ' -f1; }

download() { # url sha256 -> path
	local url="$1" sha="$2" file
	file="$downloads/$(basename "${url%%\?*}")"
	if [[ -f "$file" && "$(sha256_of "$file")" == "$sha" ]]; then
		echo "$file"; return
	fi
	step "downloading $url" >&2
	if ! curl -fsSL --retry 5 --retry-all-errors -o "$file.part" "$url"; then
		rm -f "$file.part"
		echo "download failed: $url" >&2; exit 1
	fi
	local actual; actual="$(sha256_of "$file.part")"
	if [[ "$actual" != "$sha" ]]; then
		rm -f "$file.part"
		echo "SHA-256 mismatch for $file: expected $sha, got $actual" >&2; exit 1
	fi
	mv "$file.part" "$file"
	echo "$file"
}

unpack() { # archive destination strip
	local archive="$1" dest="$2" strip="$3" staging="$2.staging"
	rm -rf "$staging" && mkdir -p "$staging"
	(cd "$staging" && cmake -E tar xf "$archive")
	local root="$staging"; [[ "$strip" != "-" ]] && root="$staging/$strip"
	[[ -d "$root" ]] || { echo "'$strip' not found in $archive" >&2; exit 1; }
	rm -rf "$dest" && mv "$root" "$dest" && rm -rf "$staging"
}

stamp_ok() { [[ -f "$1/.sourcetrail-prebuilt" && "$(cat "$1/.sourcetrail-prebuilt")" == "$2" ]]; }

aqt_bin() {
	local venv="$deps_dir/_venv"
	if [[ ! -x "$venv/bin/aqt" ]]; then
		step "installing aqtinstall $aqt_version into $venv" >&2
		python3 -m venv "$venv"
		"$venv/bin/python" -m pip install --quiet --disable-pip-version-check "aqtinstall==$aqt_version" >&2
	fi
	echo "$venv/bin/aqt"
}

build_boost() { # source-archive destination
	local archive="$1" dest="$2" src="$2.src" icu="$platform_dir/icu"
	[[ -d "$icu/include/unicode" ]] || { echo "Boost.Locale needs ICU: fetch the icu package first" >&2; exit 1; }
	rm -rf "$src" && mkdir -p "$src"
	(cd "$src" && cmake -E tar xf "$archive")
	local root; root="$(find "$src" -mindepth 1 -maxdepth 1 -type d | head -n1)"
	# cxxstd=17: the ICU 75+ headers need C++17, or b2's has_icu check fails and
	# Boost.Locale is silently built without ICU.
	(
		cd "$root"
		./bootstrap.sh --with-libraries=date_time,filesystem,locale,program_options,system >/dev/null
		./b2 -j"$(nproc)" -d0 --prefix="$dest" \
			variant=release link=static runtime-link=shared threading=multi \
			cxxflags=-fPIC cflags=-fPIC cxxstd=17 \
			boost.locale.icu=on -sICU_PATH="$icu" \
			install
	)
	rm -rf "$src"
}

# Select first, so that a manifest error stops the script (an error inside a
# process substitution would be lost).
selection="$(select_packages "$profile" "$only")"
all_entries="$(select_packages "" "")"

while IFS=$'\t' read -r name version kind url sha strip dest ahost atarget aarch aarchives amodules; do
	[[ -n "$name" ]] || continue
	destination="$platform_dir/$name"
	stamp="$version $url $sha"
	started=$SECONDS
	if stamp_ok "$destination" "$stamp"; then
		step "$name $version: up to date"; continue
	fi
	case "$kind" in
		zip|tar.gz|tar.xz)
			archive="$(download "$url" "$sha")"
			step "$name: unpacking into $destination"
			unpack "$archive" "$destination" "$strip" ;;
		file)
			file="$(download "$url" "$sha")"
			mkdir -p "$(dirname "$destination/$dest")"
			cp -f "$file" "$destination/$dest" ;;
		boost-source)
			archive="$(download "$url" "$sha")"
			step "$name: building the official source release with b2 into $destination"
			build_boost "$archive" "$destination" ;;
		aqt)
			aqt="$(aqt_bin)"
			rm -rf "$destination"
			args=(install-qt "$ahost" "$atarget" "$version" "$aarch" --outputdir "$destination")
			[[ "$aarchives" != "-" ]] && args+=(--archives ${aarchives//,/ })
			[[ "$amodules" != "-" ]] && args+=(--modules ${amodules//,/ })
			step "qt: aqt ${args[*]}"
			(cd "$deps_dir" && "$aqt" "${args[@]}") ;;
		inno-installer)
			echo "$name: an Inno Setup installer is a Windows package" >&2; exit 1 ;;
		*) echo "unknown package kind '$kind' for $name" >&2; exit 1 ;;
	esac
	echo "$stamp" > "$destination/.sourcetrail-prebuilt"
	step "$name $version: done in $((SECONDS - started)) s"
done <<< "$selection"

# Write .deps/deps.cmake from everything that is present.
{
	echo "# Generated by scripts/deps/fetch-prebuilt.sh from deps/prebuilt.json. Do not edit."
	echo "set(SOURCETRAIL_PREBUILT_PLATFORM \"$platform\")"
	while IFS=$'\t' read -r name version kind url sha strip dest _; do
		[[ -n "$name" ]] || continue
		dir="$platform_dir/$name"
		stamp_ok "$dir" "$version $url $sha" || continue
		case "$name" in
			boost) echo "set(Boost_DIR \"$(dirname "$(find "$dir/lib" -name BoostConfig.cmake | head -n1)")\")" ;;
			icu) echo "set(ICU_ROOT \"$dir\")" ;;
			sqlite) echo "set(SOURCETRAIL_SQLITE_AMALGAMATION_DIR \"$dir\")"; echo "set(SOURCETRAIL_SQLITE_VERSION \"$version\")" ;;
			tinyxml) echo "set(SOURCETRAIL_TINYXML_SOURCE_DIR \"$dir\")" ;;
			nlohmann-json) echo "set(SOURCETRAIL_NLOHMANN_JSON_INCLUDE_DIR \"$dir/include\")" ;;
			qt) echo "list(APPEND CMAKE_PREFIX_PATH \"$(find "$dir/$version" -mindepth 1 -maxdepth 1 -type d | head -n1)\")" ;;
			llvm) echo "set(LLVM_DIR \"$dir/lib/cmake/llvm\")"; echo "set(Clang_DIR \"$dir/lib/cmake/clang\")"; echo "set(SOURCETRAIL_LLVM_CRT \"glibc\")" ;;
		esac
	done <<< "$all_entries"
} > "$deps_dir/deps.cmake"
step "wrote $deps_dir/deps.cmake"
