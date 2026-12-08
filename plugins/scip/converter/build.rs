//! Links the SourcetrailDB writer shim (src/writer, ABI v2).
//!
//! The shim is found in SODB_WRITER_DIR, or else in build/writer of the
//! Sourcetrail checkout: SOURCETRAIL_ROOT, or the checkout this crate is a
//! submodule of (plugins/scip/converter), found by walking up. That is the
//! directory that `cmake -S src/writer -B build/writer` (or
//! plugins/odin/indexer/build.ps1) creates. On Windows the
//! DLL is copied next to the binaries and tests so they run from the target
//! directory.

use std::env;
use std::fs;
use std::path::{Path, PathBuf};

const LIB: &str = "sourcetrail_writer";

/// The Sourcetrail checkout: SOURCETRAIL_ROOT, or the first directory above
/// the crate that has the writer (src/writer).
fn sourcetrail_root(manifest: &Path) -> PathBuf {
    if let Some(root) = env::var_os("SOURCETRAIL_ROOT") {
        return PathBuf::from(root);
    }
    let mut dir = Some(manifest);
    while let Some(current) = dir {
        if current.join("src/writer/CMakeLists.txt").is_file() {
            return current.to_path_buf();
        }
        dir = current.parent();
    }
    panic!(
        "no Sourcetrail checkout above {}: set SOURCETRAIL_ROOT or SODB_WRITER_DIR",
        manifest.display()
    );
}

fn main() {
    println!("cargo:rerun-if-env-changed=SODB_WRITER_DIR");
    println!("cargo:rerun-if-env-changed=SOURCETRAIL_ROOT");
    let manifest = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let dir = match env::var_os("SODB_WRITER_DIR") {
        Some(d) => PathBuf::from(d),
        None => sourcetrail_root(&manifest).join("build/writer"),
    };

    // CMake puts the import library in lib/ and the DLL in bin/ (see
    // src/writer/CMakeLists.txt); on Unix the shared library lands in the
    // build directory itself or in a configuration subdirectory.
    let candidates = [
        dir.join("lib"),
        dir.join("bin"),
        dir.clone(),
        dir.join("Release"),
        dir.join("Debug"),
    ];
    let mut found = false;
    for c in &candidates {
        if c.is_dir() {
            println!("cargo:rustc-link-search=native={}", c.display());
            if has_library(c) {
                found = true;
            }
        }
    }
    if !found {
        panic!(
            "{LIB} not found under {}. Build it first: \
             cmake -S src/writer -B build/writer && \
             cmake --build build/writer --config Release, \
             or set SODB_WRITER_DIR.",
            dir.display()
        );
    }
    println!("cargo:rustc-link-lib=dylib={LIB}");

    if cfg!(not(windows)) {
        // Let the binaries find the shared library where it was built.
        for c in &candidates {
            if c.is_dir() && has_library(c) {
                println!("cargo:rustc-link-arg=-Wl,-rpath,{}", c.display());
            }
        }
    }

    if cfg!(windows) {
        let dll = dir.join("bin").join(format!("{LIB}.dll"));
        println!("cargo:rerun-if-changed={}", dll.display());
        if dll.exists() {
            // `cargo test` and `cargo run` put the link search paths that lie
            // inside the target directory on PATH, wherever the binaries end
            // up: newer Cargo builds tests under build/<crate>/<hash>/, where
            // a copy next to target/<profile>/deps is not found.
            let out = PathBuf::from(env::var("OUT_DIR").unwrap());
            copy(&dll, &out.join(format!("{LIB}.dll")));
            println!("cargo:rustc-link-search=native={}", out.display());
            // For running target/<profile>/scip2sourcetrail.exe directly.
            // OUT_DIR is target/<profile>/build/<crate>-<hash>/out, or
            // target/<profile>/build/<crate>/<hash>/out.
            if let Some(profile) = out
                .ancestors()
                .find(|a| a.file_name().is_some_and(|n| n == "build"))
                .and_then(Path::parent)
            {
                copy(&dll, &profile.join(format!("{LIB}.dll")));
                copy(&dll, &profile.join("deps").join(format!("{LIB}.dll")));
            }
        }
    }
}

fn has_library(dir: &Path) -> bool {
    [
        format!("{LIB}.lib"),
        format!("lib{LIB}.so"),
        format!("lib{LIB}.dylib"),
    ]
    .iter()
    .any(|f| dir.join(f).exists())
}

fn copy(from: &Path, to: &Path) {
    if let Some(parent) = to.parent() {
        let _ = fs::create_dir_all(parent);
    }
    let _ = fs::copy(from, to);
}
