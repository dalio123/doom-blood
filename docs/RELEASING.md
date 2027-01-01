# Making a release

1. **Set the version.** It is in `package.blood`, `web/server/package.blood`, both files in `app/apple`, `SDL_SetAppMetadata` in `app/main.c`,
   and `--version-name` in `tools/build_apps.sh`. Also raise `--version-code` there by 1, because Android only installs an update
   with a higher number.
2. **Write the changes** at the top of [CHANGELOG.md](../CHANGELOG.md), and commit.
3. **Build everything** from that commit, as in [BUILDING.md](BUILDING.md). Old builds are easy to ship by mistake, so start with empty folders:

       tools/build_web.sh WEB
       WINLIB=LIBS tools/build_windows.sh doom.exe
       tools/build_apps.sh TOOLS WORK engine linux64 linux32 win32 mac android ios

   The Android build needs the same signing key as the last release, or phones refuse the update.
4. **Test.** Run `blood test`, and check that all builds play the same session, as in [TESTING.md](TESTING.md#all-builds-must-play-the-same).
   The Windows programs can do this too, also in Wine: `doom.exe --web WAD OUT 3000` and `doom32.exe --session WAD OUT 3000`.
5. **Package:**

       tools/package_release.sh WORK/out WEB doom.exe RELEASE

   This makes the eight downloads and `SHA256SUMS.txt`. Make sure no WAD and no signing key is in them.
6. **Tag and publish:**

       git tag -a v1.0.1 -m "Doom in Blood 1.0.1"
       git push origin main v1.0.1
       gh release create v1.0.1 --draft --title "Doom in Blood 1.0.1" --notes-file NOTES.md RELEASE/*

   Look at the draft on GitHub, then publish it. Say in the notes what was tested and what wasn't.
7. **Check** by downloading the files again and running `sha256sum -c SHA256SUMS.txt`.

The GPL requires the source for every program you give out. The tag provides it, so never move a tag after publishing.
