# ![アイコン](src/data/images/win/product_icon.svg) Atarime

> まず先に書いておくとこの自作 IME は残念ながら OSS としては公開せず自分専用です。そもそも IME は個々人が好きに作ればいいと思ってるからです。
>
> — voluntas「[自作 IME に切り替えた](https://voluntas.ghost.io/jisaku-ime/)」

自分用です。GitHub Actions を無料で使うために公開しています。

Atarime は、64 ビット版 Windows 用の日本語入力ソフト（IME）です。
[Mozc](https://github.com/google/mozc) から派生しました。

## 特徴

候補の選択：

* ホームポジションのキーで候補を選べます。`a s d f h j k` で 1〜7 件目、
  `la ls ld lf lh lj lk ll` で 8〜15 件目を選びます。
* 絵文字は語が 9 件並んだあとに出るので、語が絵文字に隠れません。

入力：

* ローマ字の打ち間違いを、変換のときに 1 か所だけ補正します。
  たとえば `arigtaou` は「ありがとう」になります。
  もう一度 Space を押すと、打ったとおりの変換になります。
* 英単語を、英語と日本語を切り替えずに入力できます。
  例：`githubnipushsuru` → `GitHub に push する`。
* ローマ字としても読める英単語は、その 1 語だけを打って Space を押すと、
  日本語として不自然なら英語になります。
  ほかの文字と続けて打つと、日本語のままです。
  例：`issue`（いっすえ）は英語、`sake`（酒）は日本語。
* 英語と日本語が思ったとおりに分かれないときは、確定する前に `;` を押すと、
  日本語は英語に、英語は日本語になります。もう一度押すと元に戻ります。
  Space を押す前でも使えます。確定すると、次からその言語になります。
  例：`name` → Space →「なめ」→ `;` →「name」。
* 英語と日本語の間に、半角空白が自動で入ります。
  空白を打っても結果は同じです。
  プロパティの「入力補助」タブで、入れないようにもできます。
  例：`GitHub noso-suko-do` → `GitHub のソースコード`。
  `Tシャツ` のように英字が 1 文字のときは入りません。
* Space で入る空白は、既定で半角です。Shift+Space で全角になります。

IME のオンとオフ：

* キー設定が MS-IME のとき、Ctrl+Space で切り替わります。
* Ctrl+右 Win でオン、Ctrl+左 Win でオフになります。
* Chrome のアドレスバーと、設定で登録したアプリでは、自動でオフになります。
  Windows Terminal は最初から登録されています。
* キーとアプリは、プロパティの「IME オン/オフ」タブで変えられます。
  変更は、そのあと起動したアプリから有効になります。

その他：

* Mozc の更新を取り込みやすくするため、フォルダ・ファイル・識別子の名前は
  Mozc のままです。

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

* Mozc のコード：[BSD 3-Clause License](LICENSE)（Copyright 2010-2026 Google LLC）
* 第三者のコードとデータ：
  * [辞書](src/data/dictionary_oss/README.txt)と、そのテストデータ：複数のライセンス
  * [英単語の一覧](src/data/english_words/SCOWL_COPYRIGHT.txt)：SCOWL のライセンス
  * [負荷テストの文](src/data/test/stress_test/sentences.txt)：パブリックドメイン
  * `src/third_party`（ビルドのときにダウンロード）：各フォルダの著作権表示のとおり
