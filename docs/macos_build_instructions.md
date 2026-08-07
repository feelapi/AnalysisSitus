# Building Analysis Situs on macOS (VTK 9 / Qt 6 / Tcl 8.6)

This guide builds **Analysis Situs** from source on macOS (Apple Silicon / Intel)
against a **Homebrew-provided** dependency stack: **VTK 9**, **Qt 6**, and
**Tcl/Tk 8.6**. VTK and Qt are taken straight from Homebrew. The only from-source dependencies are the OpenCascade fork and Mobius.

> **Why Tcl 8.6 and not Tcl 9?** The `asiTcl` console channel and the OpenCascade
> 7.6 fork's `Draw` layer are written against the Tcl 8.6 C API (channel-type
> layout, `ClientData`, etc.). Tcl 9 reorganised those APIs, so the stack links
> against Homebrew's `tcl-tk@8` keg. Having `tcl-tk` (9.x) also installed is fine —
> the two kegs co-exist and we point the build explicitly at `tcl-tk@8`.

---

## 1. Build Environment

Verified configuration:

- **OS:** macOS Darwin 24.6.0 (Apple Silicon)
- **Compiler:** Apple clang 17 (`arm64-apple-darwin24`)
- **CMake:** 4.1 (≥ 3.5 works). **Note:** CMake ≥ 4.0 removed compatibility with
  `cmake_minimum_required(... < 3.5)`, which the OCCT fork and Mobius still use.
  Every `cmake` configure below therefore passes
  `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`. On CMake 3.x that flag is harmless, so it is
  safe to leave in.
- **Qt:** 6.11.1 (Homebrew `qt`, which pulls `qtbase` + `qtdeclarative`)
- **VTK:** 9.6 (Homebrew `vtk`, built against Qt 6)
- **Tcl/Tk:** 8.6.18 (Homebrew `tcl-tk@8`, keg-only)
- **OCCT:** Analysis Situs fork v7.6.0 "OpenGeom" (built from source, Draw enabled)
- **Mobius:** built from source against the OCCT fork (required — see §5)

> **Intel Macs:** replace `/opt/homebrew` with `/usr/local` throughout.

Paths used in this guide, adjust root to where you want the sources and builds to go:

```
cd "$HOME"/code # adjust to where you want to install
git clone https://gitlab.com/ssv/AnalysisSitus.git
cd AnalysisSitus
ROOT="$(pwd)"

# The two from-source dependencies (the OCCT fork, Mobius) are built under
# $ROOT/deps so they stay out of git (deps/ is in .gitignore).
mkdir -p "$ROOT/deps"
```

## 2. Prerequisites

- Xcode Command Line Tools (`xcode-select --install`)
- [Homebrew](https://brew.sh)

---

## 3. Install Dependencies

```bash
# GUI + visualization stack (Qt 6, VTK 9 built against Qt 6) and Tcl/Tk 8.6.
brew install qt vtk tcl-tk@8

# Math, image, threading, font, JSON libraries.
brew install eigen freetype freeimage rapidjson tbb

# OpenMP runtime (AppleClang ships none; needed by some asiAlgo sources).
brew install libomp
```

Key Homebrew paths to note:

- `qt`       → `/opt/homebrew/opt/qt` (frameworks under `lib/Qt*.framework`)
- `vtk`      → `/opt/homebrew/opt/vtk` (CMake config under `lib/cmake/vtk-9.6`)
- `tcl-tk@8` → `/opt/homebrew/opt/tcl-tk@8` (headers under `include/tcl-tk/`,
  libs `libtcl8.6.dylib` / `libtk8.6.dylib`)

Optionally put Qt's tools on PATH (keg-only, so they're not linked):

```bash
export PATH="/opt/homebrew/opt/qt/bin:$PATH"
```

---

## 4. Repair the Homebrew Qt keg (if needed)

Some Homebrew `qt` 6.11.x bottles ship a **broken keg** whose internal symlinks are
incomplete. This breaks VTK's `find_package(Qt6)` during the Analysis Situs
configure (§7) with errors like:

- `The imported target "Qt6::qmllint" references the file ".../bin/qmllint" but this file does not exist`
- `Imported target "Qt6::Network" includes non-existent path ".../QtNetwork.framework/Headers"`

There are two distinct breakages. If your `qt` keg is healthy you can skip this
section; otherwise apply the fixes below (idempotent, safe to re-run).

### 4.1 QML tool symlinks

The `qt` keg's `bin/qml*` tools are relative symlinks into `/opt/homebrew/bin`,
but the real binaries live in the `qtdeclarative` keg and aren't all linked there.
Link them:

```bash
QD="$(brew --prefix qtdeclarative)/bin"
for t in "$QD"/qml* "$QD"/svgtoqml; do
  [ -f "$t" ] && ln -sf "$t" "/opt/homebrew/bin/$(basename "$t")"
done

# Verify nothing in the qt keg's bin dangles:
for f in "$(brew --prefix qt)"/bin/*; do
  [ -e "$f" ] || echo "STILL DANGLING: $(basename "$f")"
done
```

### 4.2 Framework symlinks

The `qt` keg's `*.framework` directories are missing the standard macOS
`Versions/Current` link and the top-level `Headers` / binary / `Resources`
symlinks (the real headers are present under `Versions/A/Headers`). Recreate them:

```bash
cd "$(brew --prefix qt)/lib"
for fw in *.framework; do
  base="${fw%.framework}"
  [ -d "$fw/Versions/A" ] || continue
  [ -e "$fw/Versions/Current" ] || ln -s A "$fw/Versions/Current"
  [ -e "$fw/Headers" ]   || { [ -e "$fw/Versions/Current/Headers" ]   && ln -s Versions/Current/Headers   "$fw/Headers"; }
  [ -e "$fw/Resources" ] || { [ -e "$fw/Versions/Current/Resources" ] && ln -s Versions/Current/Resources "$fw/Resources"; }
  [ -e "$fw/$base" ]     || { [ -e "$fw/Versions/Current/$base" ]     && ln -s "Versions/Current/$base"    "$fw/$base"; }
done

# Verify a few headers now resolve:
for fw in QtCore QtGui QtWidgets QtNetwork QtOpenGL; do
  d="$(brew --prefix qt)/lib/$fw.framework"
  [ -e "$d/Headers" ] && echo "$fw: ok" || echo "$fw: MISSING"
done
```

---

## 5. Build the OpenCascade Analysis Situs Fork (Draw enabled)

The fork (v7.6.0 OpenGeom) restores BREP compatibility. We enable the **Draw**
module so that the `cmdTest` plugin (which uses `Draw_Chronometer`) can build.
Draw is linked against **Tcl/Tk 8.6** — the same Tcl the rest of the stack uses;
a different Tcl would load two Tcl runtimes into one process.

### 5.1 Clone

```bash
cd $ROOT/deps
git clone --depth 1 https://gitlab.com/ssv/opencascade-analysis-situs.git analysissitus-occt-fork
cd analysissitus-occt-fork
```

### 5.2 Configure with Draw + Tcl/Tk 8.6

```bash
mkdir -p build && cd build

cmake .. \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_INSTALL_PREFIX=$ROOT/deps/analysissitus-occt-fork/occt-install \
  -DCMAKE_BUILD_TYPE=Release \
  -DUSE_TBB=OFF \
  -DUSE_VTK=OFF \
  -DBUILD_MODULE_Draw=ON \
  -D3RDPARTY_TCL_DIR=/opt/homebrew/opt/tcl-tk@8 \
  -D3RDPARTY_TCL_INCLUDE_DIR=/opt/homebrew/opt/tcl-tk@8/include/tcl-tk \
  -D3RDPARTY_TCL_LIBRARY=/opt/homebrew/opt/tcl-tk@8/lib/libtcl8.6.dylib \
  -D3RDPARTY_TCL_LIBRARY_DIR=/opt/homebrew/opt/tcl-tk@8/lib \
  -D3RDPARTY_TK_DIR=/opt/homebrew/opt/tcl-tk@8 \
  -D3RDPARTY_TK_INCLUDE_DIR=/opt/homebrew/opt/tcl-tk@8/include/tcl-tk \
  -D3RDPARTY_TK_LIBRARY=/opt/homebrew/opt/tcl-tk@8/lib/libtk8.6.dylib \
  -D3RDPARTY_TK_LIBRARY_DIR=/opt/homebrew/opt/tcl-tk@8/lib
```

### 5.3 Build and install

```bash
make -j$(sysctl -n hw.logicalcpu)
make install
```

### 5.4 Verify

```bash
ls $ROOT/deps/analysissitus-occt-fork/occt-install/lib/libTKDraw.dylib
otool -L $ROOT/deps/analysissitus-occt-fork/occt-install/lib/libTKDraw.7.6.0.dylib | grep -i tcl   # libtcl8.6
```

---

## 6. Build Mobius

**Mobius** (`gitlab.com/ssv/Mobius`) is a required dependency: the field-based
`check-thickness` and `check-clearance` commands (the colored wall-thickness /
clearance maps) are built on the Mobius mesh kernel, and Analysis Situs is
configured with `-DUSE_MOBIUS=ON` in §7. Build it before configuring Analysis
Situs.

Mobius needs Eigen and — for the `cascade` module that Analysis Situs uses —
the OCCT fork from §5.

```bash
cd $ROOT/deps
git clone --depth 1 https://gitlab.com/ssv/Mobius.git mobius
cd mobius

mkdir -p build && cd build

cmake .. \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_BUILD_TYPE=Release \
  -DINSTALL_DIR=$ROOT/deps/mobius/mobius-install \
  -D3RDPARTY_DIR=/opt/homebrew \
  -D3RDPARTY_EIGEN_DIR=/opt/homebrew/include/eigen3 \
  -DUSE_OPENCASCADE=ON \
  -D3RDPARTY_OCCT_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install \
  -D3RDPARTY_OCCT_INCLUDE_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install/include/opencascade \
  -D3RDPARTY_OCCT_LIBRARY_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install/lib \
  -DUSE_TBB=OFF

make -j$(sysctl -n hw.logicalcpu)
make install
```

This produces `mobius/mobius-install/include/mobius/*.h` and
`mobius/mobius-install/lib/libmobius{Core,BSpl,Poly,Geom,Cascade,Nest,TestEngine}.dylib`.

---

## 7. Configure and Build Analysis Situs

All required source/CMake fixes are already applied in the tree (catalogued in §10).

### 7.1 Configure

```bash
cd $ROOT          # the Analysis Situs checkout itself (see §1)
mkdir -p build && cd build

cmake .. \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
  -D3RDPARTY_DIR=/opt/homebrew \
  -D3RDPARTY_QT_DIR=/opt/homebrew/opt/qt \
  -DVTK_DIR=/opt/homebrew/opt/vtk/lib/cmake/vtk-9.6 \
  -D3RDPARTY_OCCT_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install \
  -D3RDPARTY_OCCT_INCLUDE_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install/include/opencascade \
  -D3RDPARTY_OCCT_LIBRARY_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install/lib \
  -D3RDPARTY_OCCT_DLL_DIR=$ROOT/deps/analysissitus-occt-fork/occt-install/lib \
  -D3RDPARTY_eigen_INCLUDE_DIR=/opt/homebrew/include/eigen3 \
  -D3RDPARTY_rapidjson_DIR=/opt/homebrew/include \
  -D3RDPARTY_tcl_INCLUDE_DIR=/opt/homebrew/opt/tcl-tk@8/include/tcl-tk \
  -D3RDPARTY_tcl_LIBRARY_DIR=/opt/homebrew/opt/tcl-tk@8/lib \
  -D3RDPARTY_freetype_INCLUDE_DIR=/opt/homebrew/include/freetype2 \
  -D3RDPARTY_freetype_LIBRARY_DIR=/opt/homebrew/lib \
  -D3RDPARTY_freeimage_INCLUDE_DIR=/opt/homebrew/include \
  -D3RDPARTY_freeimage_LIBRARY_DIR=/opt/homebrew/lib \
  -DUSE_THREADING=ON \
  -D3RDPARTY_TBB_INCLUDE_DIR=/opt/homebrew/include \
  -D3RDPARTY_TBB_LIBRARY_DIR=/opt/homebrew/lib \
  -D3RDPARTY_tbb_LIBRARY_DIR=/opt/homebrew/lib \
  -DUSE_MOBIUS=ON \
  -D3RDPARTY_mobius_DIR=$ROOT/deps/mobius/mobius-install \
  -D3RDPARTY_mobius_INCLUDE_DIR=$ROOT/deps/mobius/mobius-install/include \
  -D3RDPARTY_mobius_LIBRARY_DIR=$ROOT/deps/mobius/mobius-install/lib \
  -D3RDPARTY_mobius_DLL_DIR=$ROOT/deps/mobius/mobius-install/lib \
  -DINSTALL_DIR=$ROOT/install
```

> The VTK configure prints a couple of benign warnings (`FindBoost`/CMP0167 and
> "Could NOT find freetype (missing: freetype_DIR)"); these do not affect the build.

### 7.2 Build

```bash
make -j$(sysctl -n hw.logicalcpu)
```

This builds the GUI (`asiExe`), the server (`asiExeServer`), and all eight Tcl
command plugins: `cmdMisc`, `cmdEngine`, `cmdRE`, `cmdDDF`, `cmdAsm`, `cmdSmm`,
`cmdTest`, `cmdMobius`. The `cmd*` plugins are produced as
`libcmd*.dylib` under `build/lin64/UnixMakefiles/lib/` (the executables go in
`bin/`).

### 7.3 Install (optional)

```bash
make install
```

---

## 8. Run Analysis Situs

The executable lands in `build/lin64/UnixMakefiles/bin/` (the directory name is
historical; it's the correct path on macOS too).

Use a launch script that sets the runtime library paths:

```bash
cat > $ROOT/build/launch_analysis_situs.sh << EOF
#!/bin/bash
ROOT="$ROOT"
export DYLD_LIBRARY_PATH="\$ROOT/deps/analysissitus-occt-fork/occt-install/lib:\$ROOT/deps/mobius/mobius-install/lib:/opt/homebrew/opt/vtk/lib:/opt/homebrew/opt/qt/lib:/opt/homebrew/opt/tcl-tk@8/lib:/opt/homebrew/lib:\$DYLD_LIBRARY_PATH"
export DYLD_FRAMEWORK_PATH="/opt/homebrew/opt/qtbase/lib:\$DYLD_FRAMEWORK_PATH"
# Tcl command/test scripts (without ASI_TCL_SCRIPTS the console logs
# "failed to source 'StandardCommands.tcl' / 'TestCommands.tcl'"):
export ASI_TCL_SCRIPTS="\$ROOT/scripts/tcl"
export ASI_TEST_SCRIPTS="\$ROOT/scripts"
export ASI_TEST_DATA="\$ROOT/data"
export ASI_TEST_CASES="\$ROOT/tests"
export ASI_TEST_DUMPING="/tmp/asi_test_dump"
mkdir -p "\$ASI_TEST_DUMPING"
exec "\$ROOT/build/lin64/UnixMakefiles/bin/asiExe" "\$@"
EOF
chmod +x $ROOT/build/launch_analysis_situs.sh
$ROOT/build/launch_analysis_situs.sh
```

A clean startup constructs the Part viewer, dockable windows, menus and toolbar
with no `cannot load` errors.

> **`$ROOT` layout note.** In §1 `$ROOT` is the Analysis Situs checkout itself
> (`.../AnalysisSitus`), and the dependencies (`analysissitus-occt-fork/`,
> `mobius/`) are built in subdirectories under `deps/`. The build tree is
> therefore `$ROOT/build`.

> **Tcl command plugins (`cmd*`).** No extra setup is needed — all eight `cmd*`
> modules load automatically at startup. `asiExe` loads them by bare library name
> (`asiTcl_Plugin::Load` → `dlopen("libcmd*.dylib")`), and CMake bakes the build
> output dir (`build/lin64/UnixMakefiles/lib/`) into the executable's `LC_RPATH`,
> so the loader resolves them there. You can confirm in batch mode:
>
> ```bash
> printf 'help\n' > /tmp/asi_smoke.tcl
> $ROOT/build/lin64/UnixMakefiles/bin/asiExe /runscript=/tmp/asi_smoke.tcl
> # prints "[INFO] Loaded cmdMisc commands." ... through "... cmdMobius commands."
> ```
>
> Note the separate `asi-plugins` directory the startup log mentions ("Looking for
> plugins at .../asi-plugins") is **only** for *additional third-party* plugins,
> is resolved relative to the current working directory (not `build/`), and on
> macOS its scan matches only `*.dll` / `*.so` — **not** `*.dylib` (see
> `exe_MainWindow.cpp`). Dropping `libcmd*.dylib` symlinks there therefore has no
> effect and is unnecessary; the `cmd*` commands are already available in the
> in-app console.

---

## 9. Running the Test Suite

Analysis Situs ships a C++ unit/integration test runner, **`asiTest`** (feature
recognition, AAG, Active Data, assemblies, modeling). Upstream it is gated to
Windows/MSVC; this tree also builds it on macOS (`CMakeLists.txt` adds
`src/asiTest` under `elseif (APPLE)`), so it is produced automatically by the
`make` in §7.2 at `build/lin64/UnixMakefiles/bin/asiTest`.

### 9.1 Run

`asiTest` needs a few environment variables (test data, scripts, a writable dump
directory) plus the usual runtime library paths:

```bash
cd $ROOT/build

export DYLD_LIBRARY_PATH=$ROOT/deps/analysissitus-occt-fork/occt-install/lib:$ROOT/deps/mobius/mobius-install/lib:/opt/homebrew/opt/vtk/lib:/opt/homebrew/opt/qt/lib:/opt/homebrew/opt/tcl-tk@8/lib:/opt/homebrew/lib:$DYLD_LIBRARY_PATH
export DYLD_FRAMEWORK_PATH=/opt/homebrew/opt/qtbase/lib:$DYLD_FRAMEWORK_PATH

export ASI_TEST_SCRIPTS=$ROOT/scripts
export ASI_TCL_SCRIPTS=$ROOT/scripts/tcl
export ASI_TEST_DATA=$ROOT/data
export ASI_TEST_CASES=$ROOT/tests
export ASI_TEST_DUMPING=/tmp/asi_test_dump
mkdir -p "$ASI_TEST_DUMPING"

./lin64/UnixMakefiles/bin/asiTest
```

An HTML report is written to `"$ASI_TEST_DUMPING"/ut_<id>/report.html`.

> The separate **Tcl test grids** under `tests/` (driven through the interpreter
> via the `test-*` commands registered by `cmdTest`) are a different layer and are
> not exercised by `asiTest`.

### 9.2 Note: AAG reference (`testJSON02.json`) and cross-platform tolerance

`asiTest_AAG[11]` (`testJSON02`, on `ANC101.brep`) compares the full AAG JSON dump
against `data/public/reference/aag/testJSON02.json`. It passes on macOS as well
thanks to the tolerant comparator (`CompareJSONApprox`, described below).

Comparing this build's output against the original Windows reference, only 7 of
~600 lines differ, and all are numerically benign:

- **5 flat edges** reported as `"smooth", 180` vs `"smooth", -180` — the same
  flat dihedral angle with opposite sign convention. Handled by `CompareJSONApprox`,
  which compares numbers as degrees modulo 360, so `+180 == -180`.
- **2 edges** differing only in the last digit (e.g. `-90.000000000000043` vs
  `-90.000000000000014`) — ordinary floating-point round-off, absorbed by the
  `1e-6` relative tolerance.

Why these differ at all: the dihedral angle is derived from surface normals via
iterative point inversion (`ShapeAnalysis_Surface::ValueOfUV`) and transcendental
surface evaluation, so results agree only to ~12–15 significant digits across
compilers / C math libraries; near tangency (`acos` close to ±1) that round-off is
amplified, and the convex/concave sign of a perfectly flat edge is arbitrary. The
`RecognizeBlends` and `AAG` JSON checks therefore use `CompareJSONApprox`, which
applies a relative numeric tolerance and compares angles modulo 360.

> If you ever do need to regenerate references on a given platform, flip
> `#undef FILE_DEBUG_GENREF` to `#define` at the top of `asiTest_AAG.cpp` (or
> `asiTest_RecognizeBlends.cpp`), run the suite once (it rewrites the refs under
> `$ASI_TEST_DATA` and reports failure), then revert the macro and rebuild.

---

## 10. Applied Fixes (Reference)

These are already in the source tree. They are macOS/clang portability fixes —
**not** version migrations — so they are safe on Windows/Linux (each is either a
macOS-only branch, a purely additive include, or a strict bug fix).

### 10.1 CMake / platform

- `cmake/asitus_Eigen.cmake`: honors `3RDPARTY_eigen_INCLUDE_DIR`, falls back to
  `find_package(Eigen3)`; also fixed a missing `${}` in `include_directories`.
- `CMakeLists.txt`: added an `elseif (APPLE)` compiler branch that enables
  Homebrew `libomp` (`-Xpreprocessor -fopenmp`, include/lib dirs, `link_libraries(omp)`),
  since AppleClang ships no OpenMP, and links `libtbb` explicitly when
  `USE_THREADING` (clang has no MSVC auto-link pragma).

### 10.2 macOS / clang portability (asiAlgo)

- `auxiliary/asiAlgo_Utils.cpp`: the `fopen_s` fallback macro guard
  `#ifdef __unix` → `#if defined(__unix) || defined(__APPLE__)` (AppleClang does
  not define `__unix`).
- `gcs/asiAlgo_Gcs.cpp`, `gcs/asiAlgo_GcsSubSystem.cpp`: added `#include <cassert>`
  (libc++ doesn't leak `assert` transitively like MSVC's STL / libstdc++).
- `re/asiAlgo_InterpolateSurfMesh.h`: `t_gridNode::operator<` made `const`
  (libc++'s `std::sort` compares `const` elements; MSVC was lax).

### 10.3 macOS-specific (asiUI / asiTcl)

- `src/asiUI/salome/Qtx.cxx`: X11/GLX block guard `#ifndef WIN32` →
  `#if !defined(WIN32) && !defined(__APPLE__)`.
- `src/asiTcl/asiTcl_Plugin.cpp`: plugin extension uses `.dylib` on Apple
  (`#ifdef __APPLE__`), `.so` elsewhere, `.dll` on Windows.

### 10.4 clang correctness (asiUI)

- `src/asiUI/datum/asiUI_DatumFormat.cpp`: passing a `QString` through a C varargs
  `asprintf` is undefined behavior that Apple clang rejects as a hard error
  (`-Wnon-pod-varargs`; MSVC only warned, C4840). Two call sites now pass
  `theValue.toUtf8().constData()` instead, guarded under `#if defined(__APPLE__)`
  so non-Apple platforms remain byte-for-byte upstream.

### 10.5 macOS OpenGL (asiVisu)

- `src/asiVisu/CMakeLists.txt`: added an `elseif (APPLE)` link branch using
  `-framework OpenGL` instead of the Linux `EGL GL` libraries (which don't exist
  on macOS; the GL context is managed by Cocoa/VTK).
- `src/asiVisu/utils/LinCheckOpenGlVersion.cpp`: this Linux helper `#include`s
  `<EGL/egl.h>` / `<GL/gl.h>`. Its body is now compiled only on
  `!_WIN32 && !__APPLE__`; on macOS a trivial stub constructor /
  `hasVersion_3_2()` is provided so the cross-platform caller
  (`asiUI_BatchFacilities.cpp`) still compiles and links.

### 10.6 cmdTest / OCCT Draw

- `src/cmdTest/CMakeLists.txt`: links `TKDraw` explicitly (the upstream file links
  no OCCT libs, which doesn't resolve `Draw_Chronometer` on macOS's strict linker).
  Cross-platform: `.lib` on Windows, `.dylib`/`.so` elsewhere.
- Requires the OCCT fork built with `-DBUILD_MODULE_Draw=ON` (§5).

---

## 11. References

- [Analysis Situs (GitLab)](https://gitlab.com/ssv/AnalysisSitus)
- [OpenCascade Analysis Situs fork (GitLab)](https://gitlab.com/ssv/opencascade-analysis-situs)
- [Mobius (GitLab)](https://gitlab.com/ssv/Mobius)
- [Analysis Situs documentation](http://analysissitus.org/)
- [OpenGeom — the OpenCascade fork (docs)](https://opengeom.org/)
