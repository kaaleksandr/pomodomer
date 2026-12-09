# Pomodomer

Pomodomer is a desktop timer for Windows. By default, you focus for 25 minutes, then take a 5-minute break. Every fourth completed focus interval earns a longer, 15-minute break.

## License

Pomodomer is licensed under the [Apache License 2.0](LICENSE).

![Pomodomer counting down a focus interval, pausing, and switching to a short break](docs/demo.gif)

## Download

Download the Windows x64 executable from [Releases](https://github.com/kaaleksandr/pomodomer/releases/latest) and double-click it to start. You can also download the ZIP and extract `pomodomer.exe`. Each release includes `SHA256SUMS.txt` with the SHA-256 digest of both downloads. English is the default on first launch. You can change the language in the window header.

## Build and run

With MinGW-w64 GCC installed, run these commands in PowerShell from the project folder.

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
.\build\pomodomer.exe
```

After the first build, you can open `build\pomodomer.exe` directly.

## Use the timer

- Select **Start** to begin. Pomodomer notifies you when the interval ends and tracks your completed focus time for the day.
- Select **Pause** to stop the countdown temporarily, **Reset** to restore the current interval's full duration, or **Skip** to move to the next interval.
- To change the schedule, adjust the interval lengths and the number of focus intervals per cycle. Select **Apply settings** to start a new session with those values.

By default, closing the window keeps the timer running in the system tray. Click the tray icon to reopen it, or right-click and choose **Exit** to quit. When you next launch Pomodomer, press **Space** to continue your saved session.

## Run tests

```powershell
powershell -ExecutionPolicy Bypass -File .\tests\run.ps1
```

## Publish a release

GitHub Actions builds the Windows x64 executable and runs the regression suite on branch pushes and pull requests. A tag such as `v1.0.0` also triggers a release. The tag must match the version in [src/version.h](src/version.h), prefixed with `v`.

Set `POMODOMER_VERSION_MAJOR`, `POMODOMER_VERSION_MINOR`, and `POMODOMER_VERSION_PATCH` in the header to the corresponding release numbers. Commit and push the release changes, then tag that commit from PowerShell.

```powershell
$version = powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\get-version.ps1
$tag = "v$version"
git tag -a $tag -m "Pomodomer $version"
git push origin $tag
```

After the build and tests pass, the workflow attaches `pomodomer-<version>-windows-x64.exe`, `pomodomer-<version>-windows-x64.zip` and `SHA256SUMS.txt` to the GitHub Release. To publish an existing tag, open **Actions → Publish Windows release → Run workflow** on the default branch and enter the tag. The workflow builds and tests that tagged revision.
