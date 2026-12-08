# macOS Packaging

The macOS packaging workflow creates a DMG for the host architecture containing:

- `Khiops.app`
- `Khiops Coclustering.app`
- `Khiops Visualization Desktop.app`

The workflow downloads the latest Visualization release and uses CPack's
DragNDrop generator to assemble all three bundles into the DMG. Each Khiops bundle
contains one MPI-enabled binary per tool, linked weakly against Open MPI. The
Visualization bundle keeps its original signature.

## Requirements

The Khiops macOS package follows Apple's macOS support policy: its minimum supported
version is the oldest macOS version officially supported by Apple. As of 2026, this
is macOS 14.0 (Sonoma). The generated app bundle therefore targets macOS 14.0. The
target is passed through `CMAKE_OSX_DEPLOYMENT_TARGET` so that the compiled binaries
advertise the same minimum version, and it is also used for `LSMinimumSystemVersion`
in the generated app bundles.

The release workflow produces one DMG for each supported architecture (`arm64` and
`x86_64`), not one DMG for each macOS version. A DMG built for one architecture must
be used on a Mac with that architecture, or through the appropriate compatibility
layer provided by macOS.

The following tools are required:

- CMake 3.22 or later
- Ninja
- Xcode Command Line Tools, including `clang`, `javac`, `codesign`, and `hdiutil`
- Open MPI available to CMake at build time
- A Java runtime to compile the Khiops JARs

Open MPI can be installed with Homebrew:

```bash
brew install open-mpi
```

The vendored runtime supplied to CMake must contain at least:

- `legal/`
- `bin/java`
- `lib/server/libjvm.dylib`

A minimal `jlink` runtime or an equivalent JRE distribution is recommended. The CI
runtime includes `java.desktop`, `java.logging` (required by jsvg), and
`jdk.crypto.ec`. The JARs are compiled with Java bytecode target 11, so the runtime
must support Java 11.

## Building

For local debugging, run these commands from the repository root, replacing the JRE
path with an absolute path:

```bash
cmake --preset macos-clang-release -B build/macos-app \
  -D MPI=ON -D TESTING=OFF -D BUILD_JARS=ON \
  -D CMAKE_JAVA_COMPILE_FLAGS="--release;11" -D KHIOPS_MACOS_APP=ON \
  -D CMAKE_OSX_DEPLOYMENT_TARGET=14.0 -D KHIOPS_MACOS_JRE_DIR=/path/to/jre
cmake --build build/macos-app --target MODL MODL_Coclustering khiops_jar norm_jar --parallel
(cd build/macos-app && cpack -G DragNDrop)
```

To include Visualization, extract `Khiops Visualization Desktop.app` from the
published DMG for the host architecture and add
`-D KHIOPS_MACOS_VISUALIZATION_APP="/path/to/Khiops Visualization Desktop.app"`
to the configure command. Without it, CMake warns and creates a DMG without
Visualization. An invalid path causes a configuration error.

Use `macos-clang-debug` instead of `macos-clang-release` for a debug build.
These commands:

1. Build the MPI-enabled binaries and Java JARs in one CMake configuration.
2. Configure the app-specific scripts and metadata through `packaging/install.cmake`.
3. Use CPack to install the `KHIOPS_MACOS_APP` component into a staging directory,
   sign the embedded binaries and bundles, and create a compressed DMG.

The build targets the architecture of the host machine. The CI workflow builds and
publishes separate DMGs for `arm64` and `x86_64`.

## MPI Runtime Selection

The app contains one executable per tool:

- `MODL_openmpi`
- `MODL_Coclustering_openmpi`

`khiops_env` searches for Homebrew Open MPI in `/opt/homebrew` on Apple Silicon and
`/usr/local` on Intel. When Open MPI is available, it launches the binary through
`mpiexec`. Otherwise, it runs the same binary in serial mode and reports that
parallel computation is unavailable.

Open MPI is needed at build time, but it does not need to be available on the target
machine for the application to run in serial mode.

## GUI Appearance

With `USE_FLATLAF=ON` (the default), each bundle includes the FlatLaf and jsvg JARs
used by the graphical interface. With `USE_FLATLAF=OFF`, the interface uses the
standard Swing appearance.

## Generated Files

The build generates temporary app files under:

```text
build/macos-app/tmp/macos-app/
```

The CI DMG contains the final bundles (Visualization is optional in local builds):

```text
Khiops.dmg/
├── Khiops.app/
│   └── Contents/
│       ├── Info.plist
│       ├── MacOS/khiops
│       └── Resources/
│           ├── bin/
│           ├── doc/licenses/
│           ├── jars/
│           └── jre/
├── Khiops Coclustering.app/
├── Khiops Visualization Desktop.app/
└── LICENSES/
```

The DMG is written to `build/Khiops-<version>.dmg`. In CI, the DMG is published as an
architecture-specific artifact.

The install component stages the binaries, JARs, JRE, licenses, generated launchers,
and bundle metadata into the application bundles.

## Signing and Notarization

Local builds use ad-hoc signing by default:

```text
codesign --force --sign - ...
```

Ad-hoc signing is sufficient for local testing, but it does not satisfy Gatekeeper
for a downloaded DMG. To sign with a Developer ID certificate, set
`KHIOPS_CODESIGN_IDENTITY` before running CPack:

```bash
export KHIOPS_CODESIGN_IDENTITY="Developer ID Application: Example (TEAMID)"
(cd build/macos-app && cpack -G DragNDrop)
codesign --force --sign "$KHIOPS_CODESIGN_IDENTITY" --timestamp "build/Khiops-$(./scripts/khiops-version).dmg"
```

CPack signs the applications and the macOS native libraries embedded in FlatLaf's
JAR, but not the DMG itself. The CI workflow signs the DMG, then notarizes and staples
it with `xcrun notarytool` and `xcrun stapler`. If notarization is rejected, the
workflow prints Apple's notarization log when it is available and does not attempt
stapling.

The signed Khiops executables use hardened runtime entitlements to allow JVM
just-in-time compilation and loading the bundled JVM and Homebrew Open MPI.
Library validation is disabled for these executables, and they accept dyld
environment variables; these exceptions permit third-party libraries to load.

## Validation

Useful checks after mounting the DMG at a chosen mount point are:

```bash
APP="/Volumes/Khiops/Khiops.app"
bash -n "$APP/Contents/Resources/bin/khiops_env"
bash -n "$APP/Contents/Resources/bin/khiops"
plutil -lint "$APP/Contents/Info.plist"
otool -l "$APP/Contents/Resources/bin/MODL_openmpi"
codesign --verify --deep --strict "$APP"
```

The `LC_BUILD_VERSION` load command reported by `otool` and the
`LSMinimumSystemVersion` value in `Info.plist` should both indicate macOS 14.0.

The generated environment can be inspected with:

```bash
"/Volumes/Khiops/Khiops.app/Contents/Resources/bin/khiops_env" --env
```

## Template Maintenance

`packaging/install.cmake` is the single source for substitutions, generation, and
installation of the app files.

- `packaging/unix/common/khiops.in` and `khiops_env/khiops_env.in` are shared by
  Linux and macOS.
- Files containing `@TOKEN@` placeholders keep the `.in` suffix and are generated
  with `configure_file`.
- Static fragments such as `java_settings.sh` and `LICENSES-README.txt` are copied
  with `configure_file(... COPYONLY)`.
- The application icons are versioned as `khiops.icns` and
  `khiops_coclustering.icns` in `packaging/common/images/` and installed directly
  into each bundle.
- The `KHIOPS_MACOS_APP` install component owns bundle paths and executable
  permissions. CPack installs it and invokes `sign-apps.cmake` before creating the DMG.