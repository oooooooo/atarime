# Atarime

Atarime is a Japanese Input Method Editor (IME) for 64-bit Windows. It is a fork
of [Mozc](https://github.com/google/mozc), and differs from it as follows.

Selecting candidates:

* Candidates are selected from the home row: `a s d f h j k` select the first
  seven, and `la ls ld lf lh lj lk ll` select the next eight.
* 15 candidates are shown at a time, instead of 9.
* Emojis come after the first nine words, so that they do not hide words.

Typing:

* One mistyped romaji key is corrected when converting. For example, `arigtaou`
  becomes ありがとう. Pressing Space again shows the conversion of
  the keys as typed.
* Space inserts a half-width space by default. Shift+Space inserts a full-width
  one.

Turning the IME on and off:

* Ctrl+Space switches it in the MS-IME keymap.
* Ctrl+Right Win turns it on, and Ctrl+Left Win turns it off.
* It is turned off automatically in the address bar of Chrome and in the
  applications listed in the settings. Windows Terminal is listed by default.

Updating:

* Windows does not have to be restarted.
* Running applications switch to the new version when they get the focus.
  Only those that were started before the first version with this feature was
  installed have to be restarted once.
* The menu of the tray icon and the About dialog show when the IME was built.

The names of folders, files and identifiers are still those of Mozc, so that its
updates can be merged easily.

Atarime is not a Google product. Report problems to the
[issues of Atarime](https://github.com/oooooooo/atarime/issues), not to Mozc.

## Install

Windows 10 version 1809 or later and administrator rights are required.

1. Get `Atarime64.msi` from
   [Releases](https://github.com/oooooooo/atarime/releases), or
   [build it](#build) if there is no release yet.
2. Open it, and allow the changes when Windows asks.

## Build

Follow [How to build Mozc in Windows](docs/build_mozc_in_windows.md), but clone
`https://github.com/oooooooo/atarime.git` instead of the repository of Mozc. The
result is `src/bazel-bin/win32/installer/Atarime64.msi`.

Only the x64 build for Windows is built and tested by the
[workflow](.github/workflows/windows.yaml) of this repository.

## License

Copyright 2010-2026 Google LLC

All Mozc code written by Google is released under
[The BSD 3-Clause License](http://opensource.org/licenses/BSD-3-Clause).
For third party code under the `src/third_party` directory, which is downloaded
for the build, see each sub directory to find the copyright notice.  Note also that
outside `src/third_party` following directories contain
third party code.

### [src/data/dictionary_oss/](src/data/dictionary_oss)

Mixed.
See [src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)

### [src/data/test/dictionary/](src/data/test/dictionary)

The same as [src/data/dictionary_oss/](src/data/dictionary_oss).
See [src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)

### [src/data/test/stress_test/](src/data/test/stress_test)

Public Domain.  See the comment in
[src/data/test/stress_test/sentences.txt](src/data/test/stress_test/sentences.txt)
