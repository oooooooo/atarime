# ![アイコン](src/data/images/win/product_icon.svg) Atarime

> まず先に書いておくとこの自作 IME は残念ながら OSS としては公開せず自分専用です。そもそも IME は個々人が好きに作ればいいと思ってるからです。
>
> — voluntas「[自作 IME に切り替えた](https://voluntas.ghost.io/jisaku-ime/)」

Atarime は、日本語と英語の間に Space を入れる人向けの IME です。

`kyouha` Space `github` Space `ni` Space `push` Space `suru` Space
→ 今日は GitHub に push する

## 特徴

### 入力

| 入力 | 変換後 | 補足 |
| --- | --- | --- |
| `arigtaou` Space | ありがとう | ローマ字の打ち間違いを 1 か所だけ補正 |
| `arigtaou` Space Space | ありg他王 | もう一度 Space で、打ったとおりの変換 |
| `githubnipushsuru` Space | GitHub に push する | 切り替えずに英語を入力 |
| `Herdrwotukau` Space | Herdr を使う | 辞書にない語も、大文字で始まり、すぐあとに助詞が続けば英語とみなす |
| `GitHub noso-suko-do` Space | GitHub のソースコード | 大文字で始まる語のあとに空白を打つと、続きはひらがなで表示 |
| `ikkaime` Space | 1 回目 | 数字が半角なら、日本語との間に半角空白 |
| `issue` Space | issue | 1 語だけで、日本語として不自然なら英語 |
| `sake` Space | 酒 | 日本語として自然なら日本語 |
| `name` Space | なめ | 英語にしたいときは、次の行 |
| `name` Space `;` | name | `;` で英語と日本語を入れ替え |
| Space | 半角空白 | 既定の設定のとき |
| Shift+Space | 全角空白 | |

Space `;` は英語と日本語の変換をトグル

### IME のオンとオフ

| 操作 | IME | 補足 |
| --- | --- | --- |
| Ctrl+Space | オンとオフを切り替え | キー設定が MS-IME のとき |
| Ctrl+右 Win | オン | Windows |
| Ctrl+左 Win | オフ | Windows |
| 右 Command | オン | Mac |
| 左 Command | オフ | Mac |
| Chrome のアドレスバーに移動 | 自動でオフ | |
| 登録したアプリに移動 | 自動でオフ | Windows Terminal は最初から登録済み |

## インストール

[Releases](https://github.com/oooooooo/atarime/releases)

### macOS 27.3 以降

1. 「プライバシーとセキュリティ」で Atarime を開く
1. 「プライバシーとセキュリティ」の「システムとアプリの保護の上書き」で /Library/Input Methods/Atarime.app を選んで許可

## ライセンス

[Mozc](https://github.com/google/mozc) から派生。
[LICENSE](LICENSE) と[第三者のライセンス](src/data/installer/credits_en.html) 参照
