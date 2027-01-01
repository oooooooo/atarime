# ![アイコン](src/data/images/win/product_icon.svg) Atarime

> まず先に書いておくとこの自作 IME は残念ながら OSS としては公開せず自分専用です。そもそも IME は個々人が好きに作ればいいと思ってるからです。
>
> — voluntas「[自作 IME に切り替えた](https://voluntas.ghost.io/jisaku-ime/)」

自分用です。GitHub Actions を無料で使うために公開しています。

Atarime は、日本語と英語の間で Space を押すだけで、IME を切り替えずに
両方を入力できる日本語入力ソフト（IME）です。

`kyouha` Space `github` Space `ni` Space `push` Space `suru` Space
→ 今日は GitHub に push する

64 ビット版 Windows で動きます。
Apple シリコンの Mac 版もありますが、開発中です。
[Mozc](https://github.com/google/mozc) から派生しました。

## 特徴

候補の選択：

* `1`〜`9` で候補を選びます。
* プロパティで「候補選択ショートカット」を「ホームポジション」にすると、
  `a s d f h j k` で 1〜7 件目、`la ls ld lf lh lj lk ll` で 8〜15 件目を選べます。
  候補が出ている間は、これらの文字から次の言葉を打ち始められません。
* 絵文字は語が 9 件並んだあとに出るので、語が絵文字に隠れません。

入力：

| 入力 | 変換後 | 補足 |
| --- | --- | --- |
| `arigtaou` Space | ありがとう | ローマ字の打ち間違いを 1 か所だけ補正 |
| `arigtaou` Space Space | ありg他王 | もう一度 Space で、打ったとおりの変換 |
| `githubnipushsuru` Space | GitHub に push する | 切り替えずに英語を入力 |
| `GitHub noso-suko-do` Space | GitHub のソースコード | 空白は打っても打たなくても同じ |
| `issue` Space | issue | 1 語だけで、日本語として不自然なら英語 |
| `sake` Space | 酒 | 日本語として自然なら日本語 |
| `name` Space | なめ | 英語にしたいときは、次の行 |
| `name` Space `;` | name | `;` で英語と日本語を入れ替え |
| Space | 半角空白 | 既定の設定のとき |
| Shift+Space | 全角空白 | |

* `;` は確定する前に押します。Space を押す前でも使えます。
  もう一度押すと元に戻り、確定すると次からその言語になります。
* 英語と日本語の間の半角空白は、`Tシャツ` のように英字が 1 文字のときは入りません。
  プロパティの「入力補助」タブで、いつも入れないようにもできます。

IME のオンとオフ：

* キー設定が MS-IME のとき、Ctrl+Space で切り替わります。
* Ctrl+右 Win でオン、Ctrl+左 Win でオフになります。
* Chrome のアドレスバーと、設定で登録したアプリでは、自動でオフになります。
  Windows Terminal は最初から登録されています。
* キーとアプリは、プロパティの「IME オン/オフ」タブで変えられます。
  変更は、そのあと起動したアプリから有効になります。

その他：

* Mozc の更新を取り込みやすくするため、Windows 版のフォルダ・ファイル・識別子の
  名前は Mozc のままです。

## インストール

### Windows

Windows 10 バージョン 1809 以降と、管理者の権限が必要です。

1. [Releases](https://github.com/oooooooo/atarime/releases) から
   `Atarime64.msi` をダウンロードします。
   まだない場合は、[ビルド](#ビルド)してください。
2. `Atarime64.msi` を開き、Windows が変更の許可を求めたら許可します。

### Mac

Apple シリコンの Mac と、macOS 12 以降が必要です。
Mozc とは別のアプリとしてインストールされます。

1. [Releases](https://github.com/oooooooo/atarime/releases) から
   `Atarime_arm64.pkg` をダウンロードして開きます。
2. Apple の公証を受けていないので、macOS が開くのを止めたら、
   [Apple の手順](https://support.apple.com/ja-jp/102445)に従って開きます。
3. インストールが終わったら、ログアウトしてログインし直します。

## ビルド

[Mozc を Windows でビルドする手順](docs/build_mozc_in_windows.md)（英語）に従います。
ただし、Mozc のリポジトリの代わりに
`https://github.com/oooooooo/atarime.git` を clone してください。
`src/bazel-bin/win32/installer/Atarime64.msi` ができます。

このリポジトリのワークフローがビルドとテストをするのは、
[Windows の x64 版](.github/workflows/windows.yaml)と、
[Mac の Apple シリコン版](.github/workflows/macos.yaml)だけです。

## C++ の検査

Linux（WSL を含む）で、リポジトリのルートから実行します。
[uv](https://docs.astral.sh/uv/) と
[Bazelisk](https://github.com/bazelbuild/bazelisk) が必要です。

```sh
git remote add upstream https://github.com/google/mozc.git  # 初回だけ
git fetch upstream  # 初回と、Mozc の更新を取り込む前
uv run src/build_tools/check_cpp.py
```

Mozc から変えた行だけを、コミットしていない変更も含めて検査します。
新しいファイルは `git add` すると対象になります。ファイルは書き換えません。

* clang-format：書式の違いを表示します。
* clang-tidy：バグになりやすい書き方を表示します。
  Linux でコンパイルできない `src/win32` と `src/gui` は対象外です。

ASan と UBSan は、テストの実行中にメモリの誤りと未定義の動作を見つけます。
Linux で、`src` から、調べるテストを指定して実行します。
メモリを多く使うので、`--jobs` で同時に動く数を抑えます。

```sh
bazelisk test --config=sanitizer --jobs=3 //session:session_test
```

## GitHub での検査

push すると、次の検査が動きます。

* [Lint](.github/workflows/lint.yaml)：
  * actionlint と zizmor：ワークフローの書き間違いと脆弱性
  * betterleaks：Mozc より後のコミットに入った、パスワードやトークン
* [CodeQL](.github/workflows/codeql.yaml)：コードの脆弱性。
  `main` への push だけで動き、リポジトリが非公開の間は動きません。

## ライセンス

* Mozc のコード：[BSD 3-Clause License](LICENSE)（Copyright 2010-2026 Google LLC）
* 第三者のコードとデータ：
  * [辞書](src/data/dictionary_oss/README.txt)と、そのテストデータ：複数のライセンス
  * [英単語の一覧](src/data/english_words/SCOWL_COPYRIGHT.txt)：SCOWL のライセンス
  * [zenz-v3.1-small](https://huggingface.co/Miwa-Keita/zenz-v3.1-small-gguf)
    （変換に使う AI モデル。ビルドのときにダウンロード）：
    [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)、作者は Miwa-Keita
  * [llama.cpp](https://github.com/ggml-org/llama.cpp)
    （zenz を動かすプログラム。ビルドのときにダウンロード）：MIT License
  * [負荷テストの文](src/data/test/stress_test/sentences.txt)：パブリックドメイン
  * `src/third_party`（ビルドのときにダウンロード）：各フォルダの著作権表示のとおり
