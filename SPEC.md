# StarPitch: definition of done

A change is done only when all of these hold.

1. **Builds on macOS CI.** `.github/workflows/build.yml` passes on `macos-latest` (CMake configure and build, VST3 and AU). The build log is uploaded as an artifact. If the macOS build was not run, the PR says so.
2. **Matches the brand.**
   - Colors: yellow `#FFC933`, dark `#151513`, navy `#0B2A4A`, cream `#F0EEDD`, blue `#2A8AD8`, sky `#4FB0EA`, pink `#FF6FA8`.
   - Fonts: Press Start 2P and VT323.
3. **No audio engine change unless asked.** `Source/PluginProcessor.cpp` DSP stays as is unless the issue asks for it. The Rubber Band mode and settings are never touched. `LICENSE` is never touched.
4. **Scoped.** Only what the issue needs is changed.
5. **Proof included.** The PR or reply shows the output of `scripts/check.sh` and any other tests run. UI changes also include a headless-browser screenshot of `ui/index.html`. Anything that cannot be verified (for example the macOS AU build on Linux) is stated plainly.
6. **Own branch.** Work happens on a branch, never pushed to `main`.
