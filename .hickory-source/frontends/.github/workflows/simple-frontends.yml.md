<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Check the Simple frontends in CI

For maintainers iterating on the Apple, Android, Windows, KDE and browser editor frontends.

Each platform job runs the same focused recipe available locally. Pull requests use the shared path selector. Every master push runs the jobs below. Windows builds the actual app folder and opens it in WebView2.
The native Windows run uses the same installed shell, locates the Rust-backed
field via Windows accessibility, and drives the large-file jump and Save keys.
A manual dispatch builds the Rust-backed editor and runs a focused
contributor replay on the selected GitHub-hosted Windows image. Completion
and signature use the controlled Python server. The occurrence replay
uses a pinned basedpyright release and holds one reply at the WebSocket.
The routes option drives the shared controlled completion inventory through
native keystrokes. Leave the optional language list blank to run all 40.
The navigation option uses basedpyright for native definition and references
and checks Back and Forward through the Windows editor.
The quick-fix option uses clangd's actual diagnostic and exercises the native
review admission check with current and obsolete drafts.
The rename option uses basedpyright to apply and reject grouped reviews
while both source panes are mounted.
The lines option checks directed native selections and exact line edits
and history in a CRLF file.
The fences option uses pinned basedpyright with ordinary and runnable
Markdown fences. It drives the native popup and history, reads the
active signature through Windows accessibility, and checks the saved
Markdown and its neighboring fence.
Selecting KDE with the fences option uses an x64 Qt workspace and native
X11 keystrokes for that same focused operation.
The inline option combines basedpyright annotations, a native inlay
pixel comparison, keyboard hover and minimap navigation.

The KDE build enables the Rust editor on both Linux architectures. Run the
installed executable far enough to load its Qt and Rust libraries, then
check that the KaTeX code, stylesheet and a font reached that same prefix.
Use a virtual Linux display to send a native edit and Save shortcut to the
installed window, then compare the saved large file with the expected bytes.

The iOS and Android fence dispatches run existing mounted replays in fresh
simulator or emulator state. Each editor variant checks ordinary and runnable
fences with the same pinned Python provider. The desktop and mobile dispatches
select their own job so a focused run does not start the general checks.

<ui:copy id="simple-9492fd1ec5-0">
name: Simple frontends
on:
  push:
    branches: [master]
  pull_request:
    branches: [master]
  workflow_dispatch:
    inputs:
      replay_platform:
        description: Platform for the focused replay
        type: choice
        options: [windows, kde, macos, ios, android]
        default: windows
      contributor_replay:
        description: Focused replay on the selected platform
        type: choice
        options: [completion, signature, occurrences, routes, navigation, quick-fix, organize-imports, rename, lines, inline, fences]
        default: completion
      routed_language_ids:
        description: Comma-separated language IDs for a focused routes retest
        type: string
        default: ''
      windows_image:
        description: Hosted Windows image for the focused replay
        type: choice
        options: [windows-latest, windows-2022]
        default: windows-latest
jobs:
  changes:
    if: github.event_name == 'pull_request'
    runs-on: ubuntu-latest
    outputs:
      browser: ${{ steps.filter.outputs.browser }}
      apple: ${{ steps.filter.outputs.apple }}
      android: ${{ steps.filter.outputs.android }}
      windows: ${{ steps.filter.outputs.windows }}
      linux: ${{ steps.filter.outputs.linux }}
    steps:
      - uses: actions/checkout@v4
        with: { fetch-depth: 0 }
      - id: filter
        shell: bash
        run: |
          checks=$(scripts/affected-checks.sh "origin/${{ github.base_ref }}")
          for platform in browser apple android windows linux; do
            if grep -qx "simple-$platform" <<<"$checks"; then
              echo "$platform=true" >> "$GITHUB_OUTPUT"
            else
              echo "$platform=false" >> "$GITHUB_OUTPUT"
            fi
          done
  browser:
    needs: [changes]
    if: always() && (github.event_name == 'push' || needs.changes.outputs.browser == 'true')
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-node@v4
        with: { node-version: '22', cache: npm, cache-dependency-path: apps/web/package-lock.json }
      - uses: extractions/setup-just@v4
      - run: npm --prefix apps/web ci
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: Swatinem/rust-cache@v2
      - run: just simple-test browser
      - run: cd apps/web && npx playwright install --with-deps chromium
      - run: just test-e2e
  apple:
    needs: [changes]
    if: always() && (github.event_name == 'push' || needs.changes.outputs.apple == 'true')
    runs-on: macos-latest
    steps:
      - uses: actions/checkout@v4
      - uses: extractions/setup-just@v4
      - run: brew install xcodegen
      - uses: actions/setup-node@v4
        with: { node-version: '22', cache: npm, cache-dependency-path: apps/web/package-lock.json }
      - run: npm --prefix apps/web ci
      - run: just simple-test apple
      - run: just simple-build ios
  android:
    needs: [changes]
    if: always() && (github.event_name == 'push' || needs.changes.outputs.android == 'true')
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: extractions/setup-just@v4
      - uses: actions/setup-java@v4
        with: { distribution: temurin, java-version: '17' }
      - uses: android-actions/setup-android@v3
      - uses: gradle/actions/setup-gradle@v4
        with: { gradle-version: '9.3.1' }
      - run: sdkmanager 'platforms;android-37.0' 'build-tools;36.0.0'
      - run: just simple-test android
  macos-imports:
    if: github.event_name == 'workflow_dispatch' && inputs.replay_platform == 'macos' && inputs.contributor_replay == 'organize-imports'
    runs-on: macos-latest
    timeout-minutes: 45
    steps:
      - uses: actions/checkout@v4
      - uses: extractions/setup-just@v4
      - uses: actions/setup-node@v4
        with: { node-version: '22', cache: npm, cache-dependency-path: apps/web/package-lock.json }
      - uses: actions/setup-python@v5
        with: { python-version: '3.12' }
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: Swatinem/rust-cache@v2
      - name: Replay TypeScript import organization in the Rust-backed macOS editor
        env:
          CARGO_PROFILE_DEV_DEBUG: '0'
        run: |
          npm --prefix apps/web ci
          python3 scripts/prepare-simple-resources.py
          cargo build --locked -p hickory-cli --example engine_client
          npm install --prefix target/refactor-provider --no-save --no-package-lock typescript-language-server@6.1.0 typescript@6.0.3
          export HICKORY_SIMPLE_TEST_ENGINE="$PWD/target/debug/examples/engine_client"
          python3 scripts/test-provider-refactor-host.py apple --organize-imports-only --rust-editor
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: macos-organize-imports
          path: target/provider-refactor-apple-actual.log
          if-no-files-found: ignore
  ios-fences:
    if: github.event_name == 'workflow_dispatch' && inputs.replay_platform == 'ios' && (inputs.contributor_replay == 'fences' || inputs.contributor_replay == 'organize-imports')
    name: Native iOS ${{ inputs.contributor_replay }} (${{ matrix.editor }})
    runs-on: macos-latest
    timeout-minutes: 45
    strategy:
      fail-fast: false
      matrix:
        editor: [stock, rust]
    steps:
      - uses: actions/checkout@v4
      - uses: extractions/setup-just@v4
      - uses: actions/setup-node@v4
        with: { node-version: '22', cache: npm, cache-dependency-path: apps/web/package-lock.json }
      - uses: actions/setup-python@v5
        with: { python-version: '3.12' }
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: Swatinem/rust-cache@v2
      - run: brew install xcodegen
      - name: Build the host engine and prepare the native resources
        env:
          CARGO_PROFILE_DEV_DEBUG: '0'
          HICKORY_IOS_REPLAY: ${{ inputs.contributor_replay }}
        shell: bash
        run: |
          npm --prefix apps/web ci
          python3 scripts/prepare-simple-resources.py
          cargo build --locked -p hickory-cli --example engine_client
          if [[ "$HICKORY_IOS_REPLAY" == organize-imports ]]; then
            npm install --prefix target/refactor-provider --no-save --no-package-lock typescript-language-server@6.1.0 typescript@6.0.3
          else
            npm install --prefix target/fence-provider --no-save --no-package-lock basedpyright@1.40.2
          fi
      - name: Replay the selected workflow in UIKit
        env:
          HICKORY_IOS_EDITOR: ${{ matrix.editor }}
          HICKORY_IOS_REPLAY: ${{ inputs.contributor_replay }}
        shell: bash
        run: |
          export HICKORY_SIMPLE_TEST_ENGINE="$PWD/target/debug/examples/engine_client"
          export HICKORY_SIMPLE_TEST_PYTHON_PROVIDER="$PWD/target/fence-provider/node_modules/basedpyright/langserver.index.js"
          device="$(xcrun simctl list devices available --json | python3 -c '
          import json, sys
          groups = json.load(sys.stdin)["devices"]
          for runtime, entries in reversed(list(groups.items())):
              if ".iOS-" in runtime:
                  for device in entries:
                      if device.get("isAvailable") and device["name"].startswith("iPhone"):
                          print(device["udid"])
                          sys.exit()
          sys.exit("No available iPhone simulator on this runner")
          ')"
          flags=()
          if [[ "$HICKORY_IOS_EDITOR" == rust ]]; then
            case "$(uname -m)" in
              arm64) rustup target add aarch64-apple-ios-sim ;;
              x86_64) rustup target add x86_64-apple-ios ;;
            esac
            flags+=(--rust-editor)
          fi
          replay=(python3 scripts/test-ios-parity.py --device "$device" --boot --temporary-device "${flags[@]}")
          if [[ "$HICKORY_IOS_REPLAY" == organize-imports ]]; then
            "${replay[@]}" --build --workflow typescript-organize-imports --receipt-dir target/ios-organize-imports
            exit
          fi
          replay+=(--workflow installed-completions --completion-language python)
          status=0
          "${replay[@]}" --build --completion-layout ordinary-fence --receipt-dir target/ios-fence-ordinary || status=$?
          "${replay[@]}" --completion-layout runnable-fence --receipt-dir target/ios-fence-runnable || status=$?
          exit "$status"
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: ios-${{ inputs.contributor_replay }}-${{ matrix.editor }}
          path: |
            target/ios-fence-*/**/*.json
            target/ios-fence-*/**/*.log
            target/ios-organize-imports/**/*.json
            target/ios-organize-imports/**/*.log
          if-no-files-found: ignore
  android-fences:
    if: github.event_name == 'workflow_dispatch' && inputs.replay_platform == 'android' && (inputs.contributor_replay == 'fences' || inputs.contributor_replay == 'organize-imports')
    name: Native Android ${{ inputs.contributor_replay }} (${{ matrix.editor }})
    runs-on: ubuntu-24.04
    timeout-minutes: 45
    strategy:
      fail-fast: false
      matrix:
        editor: [stock, rust]
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-java@v4
        with: { distribution: temurin, java-version: '17' }
      - uses: android-actions/setup-android@v3
      - uses: gradle/actions/setup-gradle@v4
        with: { gradle-version: '9.3.1' }
      - uses: actions/setup-node@v4
        with: { node-version: '22', cache: npm, cache-dependency-path: apps/web/package-lock.json }
      - uses: actions/setup-python@v5
        with: { python-version: '3.12' }
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: Swatinem/rust-cache@v2
      - name: Build the host engine and Android test app
        env:
          CARGO_PROFILE_DEV_DEBUG: '0'
          HICKORY_ANDROID_FENCE_EDITOR: ${{ matrix.editor }}
          HICKORY_ANDROID_REPLAY: ${{ inputs.contributor_replay }}
        shell: bash
        run: |
          sdkmanager 'platforms;android-37.0' 'build-tools;36.0.0' 'emulator' 'system-images;android-36;google_apis;x86_64'
          npm --prefix apps/web ci
          python3 scripts/prepare-simple-resources.py
          cargo build --locked -p hickory-cli --example engine_client
          if [[ "$HICKORY_ANDROID_REPLAY" == organize-imports ]]; then
            npm install --prefix target/refactor-provider --no-save --no-package-lock typescript-language-server@6.1.0 typescript@6.0.3
          else
            npm install --prefix target/fence-provider --no-save --no-package-lock basedpyright@1.40.2
          fi
          rustc --edition=2021 scripts/simple-android-gradle.rs -o target/simple-android-gradle
          flags=()
          if [[ "$HICKORY_ANDROID_FENCE_EDITOR" == rust ]]; then
            ndk=28.2.13676358
            sdkmanager "ndk;$ndk"
            rustup target add x86_64-linux-android
            bash crates/hick-editor/examples/android/build-jni.sh "$ANDROID_HOME/ndk/$ndk" target/android-fence-jni x86_64
            flags+=("-PeditorJniDir=$PWD/target/android-fence-jni/jni")
          fi
          target/simple-android-gradle :app:assembleDebug "${flags[@]}"
      - name: Replay the selected workflow in the Android app
        env:
          HICKORY_ANDROID_FENCE_EDITOR: ${{ matrix.editor }}
          HICKORY_ANDROID_REPLAY: ${{ inputs.contributor_replay }}
        shell: bash
        run: |
          echo 'KERNEL=="kvm", GROUP="kvm", MODE="0666", OPTIONS+="static_node=kvm"' | sudo tee /etc/udev/rules.d/99-kvm4all.rules
          sudo udevadm control --reload-rules
          sudo udevadm trigger --name-match=kvm
          sudo udevadm settle
          test -w /dev/kvm
          export ANDROID_AVD_HOME="$RUNNER_TEMP/hickory-fence-avd"
          mkdir -p "$ANDROID_AVD_HOME" target/android-fence-receipts
          avdmanager create avd -n HickoryFence -k 'system-images;android-36;google_apis;x86_64' <<<no
          if [[ "$HICKORY_ANDROID_REPLAY" == organize-imports ]]; then
            config="$ANDROID_AVD_HOME/HickoryFence.avd/config.ini"
            sed -i '/^hw\.keyboard[[:space:]]*=/d' "$config"
            printf '%s\n' 'hw.keyboard=yes' >> "$config"
          fi
          export HICKORY_ANDROID_TEST_SERIAL=emulator-5580
          emulator="$ANDROID_HOME/emulator/emulator"
          "$emulator" -avd HickoryFence -port 5580 -no-window -no-audio -no-snapshot -no-boot-anim \
            -gpu swiftshader_indirect >target/android-fence-receipts/emulator.log 2>&1 &
          emulator_pid=$!
          trap 'adb -s "$HICKORY_ANDROID_TEST_SERIAL" emu kill >/dev/null 2>&1 || kill "$emulator_pid" 2>/dev/null || true' EXIT
          timeout 180 adb -s "$HICKORY_ANDROID_TEST_SERIAL" wait-for-device
          timeout 180 bash -c 'until [[ "$(adb -s "$HICKORY_ANDROID_TEST_SERIAL" shell getprop sys.boot_completed | tr -d "\r")" == 1 ]]; do sleep 2; done'
          adb -s "$HICKORY_ANDROID_TEST_SERIAL" shell wm size 720x1600
          adb -s "$HICKORY_ANDROID_TEST_SERIAL" shell wm density 320
          adb -s "$HICKORY_ANDROID_TEST_SERIAL" shell input keyevent 82
          adb -s "$HICKORY_ANDROID_TEST_SERIAL" install apps/android-simple/app/build/outputs/apk/debug/app-debug.apk
          export HICKORY_SIMPLE_TEST_ENGINE="$PWD/target/debug/examples/engine_client"
          export HICKORY_SIMPLE_TEST_PYTHON_PROVIDER="$PWD/target/fence-provider/node_modules/basedpyright/langserver.index.js"
          if [[ "$HICKORY_ANDROID_REPLAY" == organize-imports ]]; then
            export HICKORY_ANDROID_TEST_ARTIFACTS="$PWD/target/android-fence-receipts/organize-imports"
            flags=()
            if [[ "$HICKORY_ANDROID_FENCE_EDITOR" == rust ]]; then flags+=(--rust-editor); fi
            python3 scripts/test-provider-refactor-host.py android-mounted --organize-imports-only "${flags[@]}" |
              tee target/android-fence-receipts/organize-imports.jsonl
            exit
          fi
          prefix=--android-
          if [[ "$HICKORY_ANDROID_FENCE_EDITOR" == rust ]]; then prefix=--android-rust-; fi
          status=0
          for layout in ordinary runnable; do
            export HICKORY_ANDROID_TEST_ARTIFACTS="$PWD/target/android-fence-receipts/$layout"
            python3 scripts/test-source-completion-browser.py "${prefix}${layout}-fence-python" |
              tee "target/android-fence-receipts/$layout.jsonl" || status=$?
          done
          exit "$status"
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: android-${{ inputs.contributor_replay }}-${{ matrix.editor }}
          path: target/android-fence-receipts/
          if-no-files-found: ignore
  windows:
    needs: [changes]
    if: always() && ((github.event_name == 'workflow_dispatch' && inputs.replay_platform == 'windows') || github.event_name == 'push' || needs.changes.outputs.windows == 'true')
    runs-on: ${{ inputs.windows_image == 'windows-2022' && 'windows-2022' || 'windows-latest' }}
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-node@v4
        with: { node-version: '22', cache: npm, cache-dependency-path: apps/web/package-lock.json }
      - uses: actions/setup-dotnet@v4
        with: { dotnet-version: '10.0.x' }
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: Swatinem/rust-cache@v2
      - uses: extractions/setup-just@v4
      - name: Build and open the WinForms workspace
        if: github.event_name != 'workflow_dispatch'
        shell: bash
        run: just simple-test windows
      - name: Verify large-file saves and live rooms in the native WinForms workspace
        if: github.event_name != 'workflow_dispatch'
        env:
          HICKORY_RUST_EDITOR: '1'
          HICKORY_RUST_ROOM: '1'
        shell: bash
        run: just simple-test windows
      - uses: actions/setup-python@v5
        if: github.event_name == 'workflow_dispatch'
        with: { python-version: '3.12' }
      - name: Verify the focused native WinForms replay
        if: github.event_name == 'workflow_dispatch'
        env:
          HICKORY_RUST_EDITOR: '1'
          HICKORY_WINDOWS_CONTRIBUTOR_REPLAY: ${{ inputs.contributor_replay }}
          HICKORY_SIMPLE_TEST_ROUTED_IDS: ${{ inputs.routed_language_ids }}
        shell: bash
        run: |
          HICKORY_WINDOWS_TEST_CDP=1 just simple-build windows
          if [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == occurrences ||
                "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == navigation ||
                "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == rename ||
                "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == inline ||
                "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == fences ]]; then
            provider=target/simple-windows/occurrence-provider
            mkdir -p "$provider"
            npm install --prefix "$provider" --no-save --no-package-lock basedpyright@1.40.2
            export HICKORY_SIMPLE_TEST_PYTHON_PROVIDER="$(cygpath -w "$PWD/$provider/node_modules/basedpyright/langserver.index.js")"
          fi
          if [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == routes ]]; then
            node scripts/test-simple-windows.mjs --native-routed-completion-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == navigation ]]; then
            node scripts/test-simple-windows.mjs --native-navigation-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == rename ]]; then
            node scripts/test-simple-windows.mjs --native-rename-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == lines ]]; then
            node scripts/test-simple-windows.mjs --native-lines-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == inline ]]; then
            node scripts/test-simple-windows.mjs --native-inline-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == fences ]]; then
            node scripts/test-simple-windows.mjs --native-fence-completion-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == organize-imports ]]; then
            npm install --prefix target/refactor-provider --no-save --no-package-lock typescript-language-server@6.1.0 typescript@6.0.3
            node scripts/test-simple-windows.mjs --native-organize-imports-only
          elif [[ "$HICKORY_WINDOWS_CONTRIBUTOR_REPLAY" == quick-fix ]]; then
            clangd_path="$(command -v clangd || true)"
            if [[ -z "$clangd_path" ]]; then
              clangd_path="/c/Program Files/LLVM/bin/clangd.exe"
              if [[ ! -f "$clangd_path" ]]; then
                choco install llvm --yes --no-progress
              fi
            fi
            "$clangd_path" --version
            export HICKORY_SIMPLE_TEST_CLANGD="$(cygpath -w "$clangd_path")"
            node scripts/test-simple-windows.mjs --native-quick-fix-only
          else
            node scripts/test-simple-windows.mjs "--native-contributor-${HICKORY_WINDOWS_CONTRIBUTOR_REPLAY}-only"
          fi
  linux:
    needs: [changes]
    if: always() && ((github.event_name == 'workflow_dispatch' && inputs.replay_platform == 'kde' && inputs.contributor_replay == 'fences') || github.event_name == 'push' || needs.changes.outputs.linux == 'true')
    name: Simple KDE ${{ matrix.arch }}
    runs-on: ${{ matrix.runner }}
    container: debian:13
    strategy:
      fail-fast: false
      matrix:
        include: ${{ fromJSON(github.event_name == 'workflow_dispatch' && '[{"arch":"x64","runner":"ubuntu-24.04"}]' || '[{"arch":"x64","runner":"ubuntu-24.04"},{"arch":"arm64","runner":"ubuntu-24.04-arm"}]') }}
    steps:
      - name: Install the Debian KDE toolchain
        run: |
          apt-get update
          apt-get install -y --no-install-recommends ca-certificates git curl xz-utils \
            build-essential cmake pkg-config qt6-base-dev qt6-webengine-dev qt6-websockets-dev \
            libkf6coreaddons-dev libkf6xmlgui-dev xauth xdotool xvfb
      - uses: actions/checkout@v4
        with:
          persist-credentials: false
      - uses: actions/setup-node@v4
        with:
          node-version: '22'
          cache: npm
          cache-dependency-path: apps/web/package-lock.json
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: extractions/setup-just@v4
      - name: Build and install the native KDE editor
        env:
          HICKORY_RUST_EDITOR: '1'
        run: just simple-build linux
      - name: Check the installed program and local equation assets
        run: |
          QT_QPA_PLATFORM=offscreen target/simple-linux/app/bin/hickory-simple --version
          katex=target/simple-linux/app/share/hickory-simple/katex
          test -s "$katex/katex.min.js"
          test -s "$katex/katex.min.css"
          test -s "$katex/fonts/KaTeX_Main-Regular.woff2"
      - name: Verify native KDE completion in Markdown fences
        if: github.event_name == 'workflow_dispatch'
        env:
          HICKORY_RUST_EDITOR: '1'
          QT_QPA_PLATFORM: xcb
          QTWEBENGINE_DISABLE_SANDBOX: '1'
        run: |
          provider=target/simple-linux/fence-provider
          npm install --prefix "$provider" --no-save --no-package-lock basedpyright@1.40.2
          export HICKORY_SIMPLE_TEST_PYTHON_PROVIDER="$PWD/$provider/node_modules/basedpyright/langserver.index.js"
          xvfb-run -a -s '-screen 0 1280x900x24' node scripts/test-simple-linux.mjs --native-fence-completion-only
      - name: Save a large source through the native KDE window
        if: github.event_name != 'workflow_dispatch'
        env:
          HICKORY_RUST_EDITOR: '1'
          QT_QPA_PLATFORM: xcb
          QTWEBENGINE_DISABLE_SANDBOX: '1'
        run: xvfb-run -a -s '-screen 0 1280x900x24' node scripts/test-simple-linux.mjs
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path=".github/workflows/simple-frontends.yml"><ui:paste select="#simple-9492fd1ec5-0"/></ui:file>

</ui:doc>
