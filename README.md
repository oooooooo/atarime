# Atarime

Atarime は、64 ビット版 Windows 用の日本語入力ソフト（IME）です。
[Mozc](https://github.com/google/mozc) から派生したもので、次の点が Mozc と違います。

候補の選択：

* ホームポジションのキーで候補を選べます。`a s d f h j k` で 1〜7 件目、
  `la ls ld lf lh lj lk ll` で 8〜15 件目を選びます。
* 候補を一度に 15 件表示します（Mozc は 9 件）。
* 絵文字は、語が 9 件並んだあとに出ます。語が絵文字に隠れません。

入力：

* ローマ字の打ち間違いを、変換のときに 1 か所だけ補正します。
  たとえば `arigtaou` は「ありがとう」になります。
  もう一度 Space を押すと、打ったとおりの変換になります。
* Space で入る空白は、既定で半角です。Shift+Space で全角になります。

IME のオンとオフ：

* キー設定が MS-IME のとき、Ctrl+Space で切り替わります。
* Ctrl+右 Win でオン、Ctrl+左 Win でオフになります。
* Chrome のアドレスバーと、設定で登録したアプリでは、自動でオフになります。
  Windows Terminal は最初から登録されています。

更新：

* Windows の再起動は要りません。
* 起動中のアプリは、前面に出したときに新しい版へ切り替わります。
  この機能がある版を初めて入れたときだけ、
  それより前に起動したアプリを 1 回再起動してください。
* トレイアイコンのメニューと「Atarime について」の画面に、ビルドした日時が出ます。

Mozc の更新を取り込みやすくするため、フォルダ・ファイル・識別子の名前は Mozc のままです。

Atarime は Google の製品ではありません。問題は Mozc ではなく、
[Atarime の Issues](https://github.com/oooooooo/atarime/issues) に報告してください。

## インストール

Windows 10 バージョン 1809 以降と、管理者の権限が必要です。

1. [Releases](https://github.com/oooooooo/atarime/releases) から
   `Atarime64.msi` をダウンロードします。
   まだない場合は、[ビルド](#ビルド)してください。
2. `Atarime64.msi` を開き、Windows が変更の許可を求めたら許可します。

## ビルド

[Mozc を Windows でビルドする手順](docs/build_mozc_in_windows.md)（英語）に従います。
ただし、Mozc のリポジトリの代わりに
`https://github.com/oooooooo/atarime.git` を clone してください。
`src/bazel-bin/win32/installer/Atarime64.msi` ができます。

このリポジトリの[ワークフロー](.github/workflows/windows.yaml)がビルドとテストをするのは、
Windows の x64 版だけです。

## ライセンス

Copyright 2010-2026 Google LLC

Google が書いた Mozc のコードは、すべて
[BSD 3-Clause License](http://opensource.org/licenses/BSD-3-Clause)
で公開されています。

`src/third_party` には、ビルドのときに第三者のコードがダウンロードされます。
その著作権表示は、それぞれのフォルダを見てください。
`src/third_party` のほかに、次のフォルダにも第三者のコードがあります。

### [src/data/dictionary_oss/](src/data/dictionary_oss)

複数のライセンスが混ざっています。
[src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)
を見てください。

### [src/data/test/dictionary/](src/data/test/dictionary)

[src/data/dictionary_oss/](src/data/dictionary_oss) と同じです。
[src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)
を見てください。

### [src/data/test/stress_test/](src/data/test/stress_test)

パブリックドメインです。
[src/data/test/stress_test/sentences.txt](src/data/test/stress_test/sentences.txt)
のコメントを見てください。
