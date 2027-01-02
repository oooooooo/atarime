# ATARIME

- Chrome のオムニバーや、Windows Terminal にフォーカスが移動したら IME OFF にする
  - アプリは登録可能
- C-左 Win で IME OFF、C-右 Win で IME ON
- ローマ字変化の入力ミスでも変換
- 変換候補は asdfhjkl で選択可能に
- 英語と日本語を切り替えずに入力できると便利
  - 五十音じゃなければ英語とみなす（子音＋母音なら日本語）

## 作り方

- [Mozc](https://github.com/google/mozc) を fork して改造する（2026-12-30 決定）
  - 理由：変換、候補ウィンドウ、インストーラーがそろった状態から始められるため
  - 採らなかった案：OS との接続と画面を自作し、変換エンジンだけ Mozc を使う。
    OS との接続を Windows 用と macOS 用に別々に書くことになるため
- [azooKey/AJIMEE-Bench: AJIMEE-Bench (Advanced Japanese IME Evaluation Benchmark)](https://github.com/azooKey/AJIMEE-Bench)
  で評価

## 実装の参照

- 機能の追加とバグの修正では、設計の前に Mozkey と Centaur IME の実装と issue を確認する（2027-01-02 決定）
  - 理由：どちらも Mozc を改造し、Windows と macOS の両方に配布している。
    同じ所で起きたバグと直し方が分かり、Atarime のバグを減らせるため
  - 確かめた内容（ファイル、issue の番号、無ければ「無い」）を、設計の説明に書く
- [kana-kanji-conversion · GitHub Topics](https://github.com/topics/kana-kanji-conversion)
- Mozc 本体を改造した IME（ソースコード公開）
  - [koyasi777/mozkey](https://github.com/koyasi777/mozkey)
    Mozc の fork。Windows / macOS
  - [J-KAMMA/centaur-ime](https://github.com/J-KAMMA/centaur-ime)
    Mozc と azooKey Zenzai が元。英語まじりの日本語を打てる。Windows / macOS / Linux
  - [aruiki/Asteria-Japanese-IME](https://github.com/aruiki/Asteria-Japanese-IME)
    固定した Mozc のコミットに `mozc/patches/` を当てる。Windows
  - [YAMA-TANA/fumiori-ai-ime](https://github.com/YAMA-TANA/fumiori-ai-ime)
    Mozc の fork に `mozc/overlay/` と `scripts/patch_mozc_*.py` を当てる。Windows
- Mozc を元にしていない IME（ソースコード公開）
  - [meltype/Meltype](https://github.com/meltype/Meltype)
    英語と日本語を切り替えずに打てる。変換は独自の MeltCore と Zenzai。
    GPL-3.0 なのでコードは写さない
  - [togatoga/karukan](https://github.com/togatoga/karukan)
    macOS。右 Command の単独押しでひらがな
  - [hiking90/ongeul](https://github.com/hiking90/ongeul)
    macOS の韓国語 IME。右 Command の単独押しで切り替え。アクセシビリティの許可の扱いも参考になる

## 参考

- [AI日本語IME比較。Meltype、Mozkey、Copilot Keyboardなど10製品を調べてみた | DIGOASIS](https://digoasis.com/ai-japanese-ime-comparison/)
- [自作 IME に切り替えた](https://voluntas.ghost.io/jisaku-ime/)
- [自分専用 IME は良いぞという話 - NyaRuRuが地球にいたころ](https://nyaruru.hatenablog.com/entry/2026/12/28/181923)
- [akaza-im/akaza: Rust で実装した統計的かな漢字変換による IBus/Linux 向け日本語 IME「Akaza」](https://github.com/akaza-im/akaza)
