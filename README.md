# ![アイコン](src/data/images/win/product_icon.svg) Atarime

> まず先に書いておくとこの自作 IME は残念ながら OSS としては公開せず自分専用です。そもそも IME は個々人が好きに作ればいいと思ってるからです。
>
> — voluntas「[自作 IME に切り替えた](https://voluntas.ghost.io/jisaku-ime/)」

Atarime は、日本語と英語の間に Space を入れる人向けの IME です。

`kyouha` Space `github` Space `ni` Space `push` Space `suru` Space
→ 今日は GitHub に push する

## 特徴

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

| 操作 | IME | 補足 |
| --- | --- | --- |
| Ctrl+Space | オンとオフを切り替え | キー設定が MS-IME のとき |
| Ctrl+右 Win | オン | |
| Ctrl+左 Win | オフ | |
| Chrome のアドレスバーに移動 | 自動でオフ | |
| 登録したアプリに移動 | 自動でオフ | Windows Terminal は最初から登録済み |

* キーとアプリは、プロパティの「IME オン/オフ」タブで変えられます。
  変更は、そのあと起動したアプリから有効になります。

その他：

* Mozc の更新を取り込みやすくするため、Windows 版のフォルダ・ファイル・識別子の
  名前は Mozc のままです。

## インストール

[Releases](https://github.com/oooooooo/atarime/releases) からダウンロードして開きます。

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
