# StarPitch

A free pitch shifter plugin for macOS by [StarSoftwares](https://starsoftwares.netlify.app). Shift audio up or down by 12 semitones. Drag the star up (hot) to raise pitch or down (cold) to lower it. Double-click the star to reset.

- Formats: VST3 and AU
- Intel and Apple Silicon
- Stereo only
- Adds latency. Ableton Live compensates automatically.
- Beta. Expect bugs and save your work.

## Download

- Latest release: https://github.com/StarSoftwaresDev/StarPitch/releases/latest
- Website: https://starsoftwares.netlify.app

## Install on macOS

1. Download the latest `StarPitch_v<version>-beta_Mac.dmg` from the [latest release](https://github.com/StarSoftwaresDev/StarPitch/releases/latest) and open it.
2. Right-click `StarPitch-Beta-Installer.pkg`, choose **Open**, then click **Open** again. This is needed once because the beta is not notarised by Apple.
3. Follow the steps and enter your Mac password when asked.
4. Restart your DAW and rescan plug-ins.

Files are installed to:

- `/Library/Audio/Plug-Ins/VST3/StarSoftwares/StarPitch.vst3`
- `/Library/Audio/Plug-Ins/Components/StarPitch.component`

**Ableton Live:** Settings > Plug-ins > turn on "Use VST3 Plug-In System Folders" > Rescan.

**Uninstall:** in Finder choose Go > Go to Folder, paste each path above, and delete the item.

## Feedback

Report bugs on the [issue tracker](https://github.com/StarSoftwaresDev/StarPitch/issues). Include your macOS version, your DAW and version, and what happened.

## Licence

StarPitch is licensed under the GNU Affero General Public License v3.0 (AGPLv3). See [LICENSE](LICENSE). Third-party credits are in [Installer/LICENSES.txt](Installer/LICENSES.txt).
