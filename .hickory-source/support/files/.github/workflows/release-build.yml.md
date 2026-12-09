<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# .github/workflows/release-build.yml

For: maintainers changing this file and reviewers tracing the related behavioral requirements.

Edit this entry to change the generated file. It has one constructor. References below are navigation candidates; they do not establish semantic test coverage.


Captured SHA-256: `d6420f7bb22ae51a545cb95ecfbdb9ec90cf49b5b0136fced131c0ea0e658c9a`.

<book:entry path=".github/workflows/release-build.yml">
# Build CLI archives and Simple frontend packages for both release channels.
#
# This is a `workflow_call` workflow, so it never runs on its own and never
# publishes anything. It leaves artifacts in the calling run for the caller's
# publish job to attach to a GitHub Release.
#
# Nothing here needs a self-hosted machine, a container registry, a cross-
# compilation harness, or a paid runner class — only stock GitHub-hosted
# runners, one per architecture, with no extra packages beyond NASM on
# Windows.
name: Release Build

on:
  workflow_call:
    inputs:
      ref:
        description: The commit to build. Callers must pass an explicit SHA or tag.
        required: true
        type: string
      version:
        description: Version string baked into the binary and the archive names.
        required: true
        type: string
      channel:
        description: Channel selecting the qualification checks.
        type: string
        default: stable

jobs:
  build:
    name: ${{ matrix.target }}
    runs-on: ${{ matrix.os }}
    strategy:
      # One broken target should not hide whether the others built. The
      # publish job requires the whole matrix anyway.
      fail-fast: false
      matrix:
        include:
          # Every Linux target is built on a runner of its own architecture.
          # Cross-compiling looked tempting until the dependency tree was
          # actually read: ring, libsodium-sys (autotools, not the cc crate),
          # zstd-sys, bzip2-sys, and lzma-sys each compile C, so a cross build
          # means getting a compiler, an archiver, and an autotools --host
          # triple right five times over. A native runner needs none of that.
          #
          # ubuntu-22.04, not -latest: the binary links against the runner's
          # glibc, so building on the oldest image still supported is what
          # decides how old a user's distribution may be (glibc 2.35 —
          # Ubuntu 22.04, Debian 12, RHEL 9).
          - target: x86_64-unknown-linux-gnu
            os: ubuntu-22.04
            smoke: native
          # If arm64 Linux runners are not available on this account, this is
          # the one line to delete: the other four artifacts are unaffected,
          # and docs/users/install.md says to build from source.
          - target: aarch64-unknown-linux-gnu
            os: ubuntu-22.04-arm
            smoke: native
          - target: aarch64-apple-darwin
            os: macos-15
            smoke: native
          - target: x86_64-apple-darwin
            os: macos-15-intel
            smoke: native
          - target: x86_64-pc-windows-msvc
            os: windows-latest
            smoke: version-only

    steps:
      - uses: actions/checkout@v4
        with:
          ref: ${{ inputs.ref }}

      - uses: actions/setup-node@v4
        with:
          node-version: 22

      - uses: dtolnay/rust-toolchain@1.96.1
        with:
          targets: ${{ matrix.target }}

      - uses: Swatinem/rust-cache@v2
        with:
          key: release-${{ matrix.target }}

      - name: Install NASM
        if: runner.os == 'Windows'
        # ring assembles its x86_64 primitives with NASM on MSVC targets, and
        # the runner image does not guarantee it.
        shell: bash
        run: |
          choco install nasm -y --no-progress
          echo "C:\Program Files\NASM" >> "$GITHUB_PATH"

      - name: Build and package
        # bash on every OS (Git Bash on Windows) so one script serves all
        # five targets and a maintainer can reproduce it with `just dist`.
        shell: bash
        run: scripts/dist.sh "${{ matrix.target }}" "${{ inputs.version }}"

      - name: Install the sandbox the smoke test needs
        if: matrix.smoke == 'native' && runner.os == 'Linux'
        # Cells run confined by DEFAULT, so `hick test` below needs bubblewrap
        # exactly as a user's machine does. Mirrors ci.yml, including the
        # Ubuntu 24.04 AppArmor userns workaround, and proves confinement
        # works before testing as if it does.
        run: |
          sudo apt-get update && sudo apt-get install -y bubblewrap
          sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 || true
          bwrap --unshare-all --ro-bind / / --tmpfs /tmp --proc /proc --dev /dev \
                --die-with-parent -- /bin/sh -c 'echo confined'

      - name: Smoke test the binary that was just built
        if: matrix.smoke == 'native'
        shell: bash
        env:
          TARGET: ${{ matrix.target }}
        # Unpacked from the archive rather than run out of target/, so this
        # tests the thing that gets uploaded, not the thing that got built.
        run: |
          set -euo pipefail

          # A cross-compiled artifact cannot be run here, and the failure it
          # produces ("cannot execute binary file", or on macOS an opaque
          # Rosetta error) looks exactly like a broken build. Decide from the
          # target triple and `uname -m` rather than from a hand-maintained
          # matrix flag, so adding a target cannot silently arrange for a
          # binary to be executed on the wrong machine.
          target_arch="${TARGET%%-*}"
          case "$(uname -m)" in
            arm64|aarch64) runner_arch=aarch64 ;;
            amd64|x86_64)  runner_arch=x86_64 ;;
            *)             runner_arch="$(uname -m)" ;;
          esac
          if [ "$target_arch" != "$runner_arch" ]; then
            echo "::notice title=Smoke test skipped::$TARGET was cross-compiled on a" \
                 "$runner_arch runner, which cannot execute a $target_arch binary." \
                 "The archive is still uploaded and published; what it promises is" \
                 "recorded in docs/guarantees/release/a-download-runs-without-a-rust-toolchain.md."
            exit 0
          fi

          cd dist
          tar -xzf "hick-${{ inputs.version }}-${{ matrix.target }}.tar.gz"
          cd "hick-${{ inputs.version }}-${{ matrix.target }}"
          ./hick --version
          ./hick --help > /dev/null
          # text-tools-tour needs nothing but a POSIX shell, so it is the one
          # example that is a fair check on any machine.
          ./hick test examples/text-tools-tour.md
          # The language server ships in the same archive, so it is verified
          # here too. It speaks LSP over stdio and has no --version; closed
          # stdin is the one input that makes it exit rather than wait, so an
          # exit code is a real check that the binary loads and runs.
          printf '' | ./hick-lsp

      - name: Smoke test the binary that was just built (Windows)
        if: matrix.smoke == 'version-only'
        shell: bash
        # Windows gets --version only: executing a document shells out to
        # `sh`, which Windows has no guarantee of (Git Bash and WSL both
        # provide one, but the runner's presence of it proves nothing about
        # a user's machine). Documented in docs/users/install.md.
        run: |
          set -euo pipefail
          cd dist
          7z x "hick-${{ inputs.version }}-${{ matrix.target }}.zip" > /dev/null
          "hick-${{ inputs.version }}-${{ matrix.target }}/hick.exe" --version
          test -f "hick-${{ inputs.version }}-${{ matrix.target }}/hick-lsp.exe"

      - uses: actions/upload-artifact@v4
        with:
          name: hick-${{ matrix.target }}
          # Only the archives and their checksums; the staged directory is
          # removed by scripts/dist.sh.
          path: |
            dist/*.tar.gz
            dist/*.zip
            dist/*.sha256
          if-no-files-found: error
          retention-days: 7

  simple:
    name: Simple ${{ matrix.target }}
    runs-on: ${{ matrix.runner }}
    strategy:
      fail-fast: false
      matrix:
        include:
          - { platform: browser, target: browser, runner: ubuntu-24.04 }
          - { platform: macos, target: macos-arm64, runner: macos-15 }
          - { platform: macos, target: macos-x64, runner: macos-15-intel }
          - { platform: ios, target: ios-simulator-arm64, runner: macos-15 }
          - { platform: android, target: android, runner: ubuntu-24.04 }
          - { platform: windows, target: windows-x64, runner: windows-2025 }
          - { platform: windows, target: windows-arm64, runner: windows-11-arm }
    env:
      PLATFORM: ${{ matrix.platform }}
      TARGET: ${{ matrix.target }}
      VERSION: ${{ inputs.version }}
      CARGO_PROFILE_DEV_DEBUG: '0'
      CARGO_INCREMENTAL: '0'
    steps:
      - uses: actions/checkout@v4
        with:
          ref: ${{ inputs.ref }}
          persist-credentials: false
      - uses: actions/setup-node@v4
        with:
          node-version: '22'
          cache: npm
          cache-dependency-path: apps/web/package-lock.json
      - uses: extractions/setup-just@v4
      - uses: dtolnay/rust-toolchain@1.96.1
        if: matrix.platform == 'windows' || matrix.platform == 'macos'
      - name: Select the native Windows ARM64 Rust toolchain
        if: matrix.target == 'windows-arm64'
        shell: bash
        run: |
          rustup toolchain install 1.96.1-aarch64-pc-windows-msvc --profile minimal
          echo "RUSTUP_TOOLCHAIN=1.96.1-aarch64-pc-windows-msvc" >> "$GITHUB_ENV"
      - name: Install NASM for the x64 workspace host
        if: matrix.target == 'windows-x64'
        shell: bash
        run: |
          choco install nasm -y --no-progress
          echo "C:\Program Files\NASM" >> "$GITHUB_PATH"
      - uses: actions/setup-dotnet@v4
        if: matrix.platform == 'windows' || matrix.platform == 'macos'
        with:
          dotnet-version: '10.0.x'
      - uses: actions/setup-java@v4
        if: matrix.platform == 'android'
        with:
          distribution: temurin
          java-version: '17'
      - uses: gradle/actions/setup-gradle@v4
        if: matrix.platform == 'android'
        with:
          gradle-version: '9.3.1'
      - name: Use the hosted Android SDK
        if: matrix.platform == 'android'
        shell: bash
        run: |
          if [[ ! -f "$ANDROID_HOME/platforms/android-37.0/android.jar" ||
                ! -x "$ANDROID_HOME/build-tools/36.0.0/aapt2" ]]; then
            "$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" \
              'platforms;android-37.0' 'build-tools;36.0.0'
          fi
      - if: runner.os == 'macOS'
        run: brew install xcodegen
      - name: Select Xcode for the native Simple frontend
        if: runner.os == 'macOS'
        shell: bash
        run: |
          developer_dir=/Applications/Xcode_26.3.app/Contents/Developer
          DEVELOPER_DIR="$developer_dir" xcodebuild -version
          echo "DEVELOPER_DIR=$developer_dir" >> "$GITHUB_ENV"
      - run: npm --prefix apps/web ci
      - name: Build and package the Simple frontend
        shell: bash
        run: |
          set -euo pipefail
          mkdir -p dist/simple
          asset="dist/simple/hickory-simple-$VERSION-$TARGET"
          case "$PLATFORM" in
            browser)
              just simple-build browser
              test -f apps/web/dist-simple/simple.html
              tar -czf "$asset.tar.gz" -C apps/web/dist-simple .
              ;;
            macos)
              just build-desktop-app Release
              app="target/simple-app/Release/Hickory Simple.app"
              test -x "$app/Contents/MacOS/HickorySimpleMac"
              test -x "$app/Contents/MacOS/hickory-simple-host"
              codesign --verify --deep --strict "$app"
              ditto -c -k --keepParent "$app" "$asset.zip"
              ;;
            ios)
              python3 scripts/prepare-simple-resources.py
              xcodegen generate --spec apps/apple-simple/project.yml
              xcodebuild -project apps/apple-simple/HickorySimple.xcodeproj \
                -scheme HickorySimpleMobile -configuration Release -sdk iphonesimulator \
                -destination 'generic/platform=iOS Simulator' -derivedDataPath target/simple-release-ios \
                ARCHS=arm64 CODE_SIGNING_ALLOWED=NO build
              app=target/simple-release-ios/Build/Products/Release-iphonesimulator/HickorySimpleMobile.app
              test -x "$app/HickorySimpleMobile"
              ditto -c -k --keepParent "$app" "$asset.zip"
              ;;
            android)
              just simple-build android
              cp apps/android-simple/app/build/outputs/apk/debug/app-debug.apk "$asset.apk"
              test -s "$asset.apk"
              ;;
            windows)
              just simple-build windows
              test -s target/simple-windows/app/HickorySimple.exe
              test -s target/simple-windows/app/hickory-simple-host.exe
              test -f target/simple-windows/app/web/simple.html
              tar -czf "$asset.tar.gz" -C target/simple-windows/app .
              ;;
          esac
          cd dist/simple
          for file in hickory-simple-*; do
            test -s "$file"
            if command -v sha256sum >/dev/null; then
              sha256sum "$file" > "$file.sha256"
            else
              shasum -a 256 "$file" > "$file.sha256"
            fi
          done
      - uses: actions/upload-artifact@v4
        with:
          name: simple-${{ matrix.target }}
          path: dist/simple/*
          if-no-files-found: error
          retention-days: 7

  kde:
    name: Simple KDE ${{ matrix.arch }}
    runs-on: ${{ matrix.runner }}
    container: debian:13
    strategy:
      fail-fast: false
      matrix:
        include:
          - { arch: x64, runner: ubuntu-24.04 }
          - { arch: arm64, runner: ubuntu-24.04-arm }
    env:
      TARGET: linux-${{ matrix.arch }}
      VERSION: ${{ inputs.version }}
      CARGO_PROFILE_DEV_DEBUG: '0'
      CARGO_INCREMENTAL: '0'
    steps:
      - name: Install the Debian KDE toolchain
        run: |
          apt-get update
          apt-get install -y --no-install-recommends ca-certificates git curl xz-utils \
            build-essential cmake pkg-config qt6-base-dev qt6-webengine-dev \
            libkf6coreaddons-dev libkf6xmlgui-dev
      - uses: actions/checkout@v4
        with:
          ref: ${{ inputs.ref }}
          persist-credentials: false
      - uses: actions/setup-node@v4
        with:
          node-version: '22'
          cache: npm
          cache-dependency-path: apps/web/package-lock.json
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: extractions/setup-just@v4
      - name: Package the relocatable KDE installation tree
        shell: bash
        run: |
          set -euo pipefail
          just simple-build linux
          test -x target/simple-linux/app/bin/hickory-simple
          mkdir -p dist/simple
          file="hickory-simple-$VERSION-$TARGET.tar.gz"
          tar -czf "dist/simple/$file" -C target/simple-linux/app .
          cd dist/simple
          sha256sum "$file" > "$file.sha256"
      - uses: actions/upload-artifact@v4
        with:
          name: simple-linux-${{ matrix.arch }}
          path: dist/simple/*
          if-no-files-found: error
          retention-days: 7

  # The acceptance test from issue #12, run the way a stranger would: a clean
  # machine with no Rust toolchain and no checkout, given nothing but the
  # tarball. `hick test examples/` re-executes every cell in all three
  # example documents, so it exercises the executor, the parser, the weaver,
  # and the drift comparison — not just `--version`.
  clean-machine:
    if: inputs.channel == 'stable'
    name: clean machine (no Rust toolchain)
    needs: [build]
    runs-on: ubuntu-latest
    steps:
      - uses: actions/download-artifact@v4
        with:
          name: hick-x86_64-unknown-linux-gnu
          path: dist

      - name: Install what the example documents themselves invoke
        # Mirrors the same installs in ci.yml. These are the example
        # documents' dependencies, not hick's. The R chapter of the grand
        # tour stays behind its feature flag, so R is not installed here.
        #
        # Note the runner: the artifact was built on ubuntu-22.04 and is run
        # here on ubuntu-latest, so this also checks the binary is not tied to
        # the image it was built on.
        run: |
          curl -fsSL -o /tmp/duckdb.zip \
            https://github.com/duckdb/duckdb/releases/download/v1.5.5/duckdb_cli-linux-amd64.zip
          sudo unzip -o /tmp/duckdb.zip -d /usr/local/bin
          duckdb --version
          curl -LsSf https://astral.sh/uv/install.sh | sh
          echo "$HOME/.local/bin" >> "$GITHUB_PATH"

      - name: Install the sandbox the examples run under
        # Cells run confined by default; a clean machine still needs
        # bubblewrap, which is exactly what docs/users/install.md tells a
        # Linux user. Mirrors ci.yml's AppArmor userns workaround.
        run: |
          sudo apt-get update && sudo apt-get install -y bubblewrap
          sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 || true
          bwrap --unshare-all --ro-bind / / --tmpfs /tmp --proc /proc --dev /dev \
                --die-with-parent -- /bin/sh -c 'echo confined'

      - name: Prove there is no Rust toolchain in play
        run: |
          rustup self uninstall -y || true
          if command -v cargo >/dev/null 2>&1; then
            echo "::error::cargo is still on PATH; this job is meant to prove the"
            echo "::error::downloaded binary needs no Rust toolchain."
            exit 1
          fi

      - name: Unpack and run the examples
        run: |
          set -euo pipefail
          cd dist
          tar -xzf "hick-${{ inputs.version }}-x86_64-unknown-linux-gnu.tar.gz"
          cd "hick-${{ inputs.version }}-x86_64-unknown-linux-gnu"
          ./hick --version
          # One shipped document runs `hick` from inside a cell, and cells run
          # confined: the sandbox gives them a tmpfs $HOME and binds back only
          # the directories a person installs tools into, so `./hick` in the
          # unpacked archive is not reachable from inside one however PATH is
          # set. Installing it is also what this job is really testing — a
          # stranger who downloads the archive puts the binary somewhere, and
          # `~/.local/bin` is where `scripts/install.sh` puts it.
          mkdir -p "$HOME/.local/bin"
          install -m 0755 ./hick "$HOME/.local/bin/hick"
          export PATH="$HOME/.local/bin:$PATH"
          provider_dir="$PWD/code-models/typescript"
          (cd "$provider_dir" && npm ci)
          export PATH="$provider_dir:$PATH"
          ./hick test examples/
</book:entry>

</book:doc>
