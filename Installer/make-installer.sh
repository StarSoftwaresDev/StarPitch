#!/bin/bash
set -euo pipefail

die() { echo "ERROR: $*" >&2; exit 1; }
step() { echo "==> $*"; }
CONTACT="abdsdn0@gmail.com"
VERSION="0.2.0"
SRC_URL="https://github.com/StarSoftwares/StarPitch"

BUILD=~/Desktop/StarPitch/01_Plugins/StarPitch/Source/build-release/StarPitch_artefacts/Release
OUTDIR=~/Desktop/StarPitch/01_Plugins/StarPitch/Builds
DMG="$OUTDIR/StarPitch_v${VERSION}-beta_Mac.dmg"
FULL_AGPL=~/Desktop/StarPitch/LICENSE   # optional: full AGPLv3 text, appended if present

# ---------- checks ----------
step "Checking tools and inputs"
for tool in codesign pkgbuild productbuild plutil hdiutil; do
  command -v "$tool" > /dev/null 2>&1 || die "required tool '$tool' not found (this script must run on macOS with Xcode command line tools)"
done
[ -d "$BUILD/VST3/StarPitch.vst3" ] || die "VST3 build not found: $BUILD/VST3/StarPitch.vst3 (build the Release target first)"
[ -d "$BUILD/AU/StarPitch.component" ] || die "AU build not found: $BUILD/AU/StarPitch.component (build the Release target first)"
if [ ! -f "$FULL_AGPL" ]; then
  echo "WARNING: $FULL_AGPL not found; full AGPLv3 text will not be appended to LICENSE.txt" >&2
fi

mkdir -p "$OUTDIR"
T=$(mktemp -d "${TMPDIR:-/tmp}/pkgbuild-tmp.XXXXXX")
trap 'rm -rf "$T"' EXIT
rm -f "$DMG"
mkdir -p "$T"/vst3 "$T"/au "$T"/scripts "$T"/res "$T"/pkgs "$T"/dmg

step "Copying and signing plugins"

# ---------- plugins from the build ----------
cp -R "$BUILD/VST3/StarPitch.vst3" "$T/vst3/"
cp -R "$BUILD/AU/StarPitch.component" "$T/au/"
codesign --force --deep --sign - "$T/vst3/StarPitch.vst3"
codesign --force --deep --sign - "$T/au/StarPitch.component"

# ---------- README ----------
cat > $T/res/README.txt << EOF
StarPitch Beta $VERSION for macOS
by StarSoftwares

WHAT IT IS
A pitch shifter. Moves audio up or down by 12 semitones.
Drag the star up or down. Hot star = pitch up. Cold star = pitch down.
Double-click the star to reset.

INSTALL
1. Right-click StarPitch-Beta-Installer.pkg. Choose Open. Click Open again.
   (First time only. This beta is not yet notarised by Apple.)
2. Follow the steps. Enter your Mac password when asked.
3. Restart Ableton Live (or your DAW) and rescan plug-ins.

WHERE THE FILES GO
/Library/Audio/Plug-Ins/VST3/StarSoftwares/StarPitch.vst3
/Library/Audio/Plug-Ins/Components/StarPitch.component

ABLETON LIVE
Settings > Plug-ins > turn on "Use VST3 Plug-In System Folders" > Rescan.
Find StarPitch in the Plug-ins section of the browser.

UNINSTALL
In Finder choose Go > Go to Folder. Paste each path below. Delete the item.
/Library/Audio/Plug-Ins/VST3/StarSoftwares
/Library/Audio/Plug-Ins/Components/StarPitch.component

REQUIREMENTS
macOS 11 or later. Intel or Apple Silicon.
A 64-bit host that supports VST3 or Audio Units.

KNOWN LIMITS
- Beta software. Expect bugs. Save your work often.
- Stereo only.
- The effect adds latency. Ableton Live compensates automatically.

LICENCE
StarPitch is free software, licensed under the GNU Affero General Public
License version 3 (AGPLv3). Source code: $SRC_URL

FEEDBACK
$CONTACT
Please include: macOS version, DAW and version, what happened.
EOF

# ---------- LICENSE ----------
cat > $T/res/LICENSE.txt << EOF
STARPITCH BETA $VERSION - LICENCE

StarPitch
Copyright (c) 2026 StarSoftwares

StarPitch is free software: you can redistribute it and/or modify it under
the terms of the GNU Affero General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.

StarPitch is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
A PARTICULAR PURPOSE. See the GNU Affero General Public License for more
details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see https://www.gnu.org/licenses/agpl-3.0.html

SOURCE CODE
The complete source code of StarPitch is available at:
$SRC_URL

BETA SOFTWARE
StarPitch Beta is unfinished. Expect bugs. Save your work often.
StarSoftwares may change it, or stop offering it, at any time.

CONTACT
$CONTACT

THIRD-PARTY SOFTWARE
See LICENSES.txt for the components used by StarPitch.
EOF
if [ -f "$FULL_AGPL" ]; then
  printf '\n\n----------------------------------------------------------------\nGNU AFFERO GENERAL PUBLIC LICENSE, VERSION 3\n----------------------------------------------------------------\n\n' >> $T/res/LICENSE.txt
  cat "$FULL_AGPL" >> $T/res/LICENSE.txt
fi

# ---------- Installer screens ----------
cat > $T/res/welcome.html << EOF
<html><body style="font-family:-apple-system,Helvetica;font-size:14px">
<h2>Welcome to StarPitch Beta $VERSION</h2>
<p>This installer puts StarPitch on your Mac in two formats: VST3 and Audio Units.</p>
<p>It takes a few seconds. Click Continue.</p>
<p>by StarSoftwares</p>
</body></html>
EOF
cat > $T/res/conclusion.html << 'EOF'
<html><body style="font-family:-apple-system,Helvetica;font-size:14px">
<h2>Everything is ready</h2>
<p>StarPitch is installed.</p>
<ol>
<li>Restart Ableton Live (or your DAW).</li>
<li>In Live: Settings &gt; Plug-ins &gt; Rescan.</li>
<li>Find StarPitch in the Plug-ins section. Drop it on an audio track.</li>
</ol>
<p>Drag the star up for higher pitch. Drag it down for lower pitch.</p>
<p>Thank you for testing. - StarSoftwares</p>
</body></html>
EOF

cat > $T/dist.xml << EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>StarPitch Beta $VERSION</title>
  <organization>com.starsoftwares</organization>
  <welcome file="welcome.html" mime-type="text/html"/>
  <readme file="README.txt" mime-type="text/plain"/>
  <license file="LICENSE.txt" mime-type="text/plain"/>
  <conclusion file="conclusion.html" mime-type="text/html"/>
  <options customize="never" require-scripts="false" hostArchitectures="x86_64,arm64"/>
  <domains enable_localSystem="true" enable_currentUserHome="false" enable_anywhere="false"/>
  <choices-outline>
    <line choice="default">
      <line choice="vst3"/>
      <line choice="au"/>
    </line>
  </choices-outline>
  <choice id="default"/>
  <choice id="vst3" visible="false"><pkg-ref id="com.starsoftwares.starpitch.vst3"/></choice>
  <choice id="au" visible="false"><pkg-ref id="com.starsoftwares.starpitch.au"/></choice>
  <pkg-ref id="com.starsoftwares.starpitch.vst3" version="$VERSION" onConclusion="none">vst3.pkg</pkg-ref>
  <pkg-ref id="com.starsoftwares.starpitch.au" version="$VERSION" onConclusion="none">au.pkg</pkg-ref>
</installer-gui-script>
EOF

# ---------- postinstall ----------
cat > $T/scripts/postinstall << 'EOF'
#!/bin/bash
rm -rf /Library/Audio/Plug-Ins/VST3/StarPitch.vst3
xattr -cr /Library/Audio/Plug-Ins/VST3/StarSoftwares/StarPitch.vst3 2>/dev/null
xattr -cr /Library/Audio/Plug-Ins/Components/StarPitch.component 2>/dev/null
exit 0
EOF
chmod +x $T/scripts/postinstall

# ---------- packages ----------
step "Building packages"
for k in vst3 au; do
  pkgbuild --analyze --root $T/$k $T/$k.plist > /dev/null
  plutil -replace 0.BundleIsRelocatable -bool false $T/$k.plist
done
pkgbuild --root $T/vst3 --component-plist $T/vst3.plist \
  --install-location /Library/Audio/Plug-Ins/VST3/StarSoftwares \
  --identifier com.starsoftwares.starpitch.vst3 --version $VERSION \
  --scripts $T/scripts $T/pkgs/vst3.pkg
pkgbuild --root $T/au --component-plist $T/au.plist \
  --install-location /Library/Audio/Plug-Ins/Components \
  --identifier com.starsoftwares.starpitch.au --version $VERSION \
  --scripts $T/scripts $T/pkgs/au.pkg

productbuild --distribution $T/dist.xml --resources $T/res --package-path $T/pkgs \
  $T/dmg/StarPitch-Beta-Installer.pkg

cp $T/res/README.txt $T/res/LICENSE.txt $T/dmg/

step "Creating disk image"
hdiutil create -volname "StarPitch Beta" -srcfolder $T/dmg -ov -format UDZO "$DMG"
[ -f "$DMG" ] || die "DMG was not created: $DMG"
ls -lh "$DMG"
step "Done: $DMG"
open "$OUTDIR" || true
