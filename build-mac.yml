name: Build Quagmire 3 for Mac
on: workflow_dispatch   # runs when you press the "Run workflow" button
jobs:
  mac:
    # Two of GitHub's Macs are asked at once (Apple Silicon and Intel), because either queue can get stuck for a while.
    # Both build the same Universal app (runs natively on Apple Silicon and Intel Macs). Use whichever download appears;
    # a job that never gets a Mac fails on its own without spoiling the other.
    strategy:
      fail-fast: false
      matrix:
        runner: [macos-15, macos-15-intel]
    runs-on: ${{ matrix.runner }}
    continue-on-error: true
    timeout-minutes: 30
    env:
      MACOSX_DEPLOYMENT_TARGET: "11.0"   # the app runs on macOS 11 and later
    steps:
      - uses: actions/checkout@v4
      - name: Build SDL2 into the app (Apple Silicon + Intel)
        run: |
          curl -sSL -o sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz
          tar xzf sdl.tar.gz
          cmake -S SDL2-2.30.9 -B sdl-build -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_INSTALL_PREFIX="$PWD/sdl"
          cmake --build sdl-build -j 4
          cmake --install sdl-build
      - name: Build and self-test
        run: |
          export PATH="$PWD/sdl/bin:$PATH"
          make CXX=clang++ CXXFLAGS="-O2 -mmacosx-version-min=11.0 -arch arm64 -arch x86_64" SDL_LIBS="$(sdl2-config --static-libs)"
          lipo -info quagmire3
          ./quagmire3 --selftest levels
      - name: Make the app and disk image
        run: bash mac/make_app.sh
      - uses: actions/upload-artifact@v4
        with:
          name: Quagmire3-Mac-${{ matrix.runner }}
          path: dist/Quagmire 3.dmg
