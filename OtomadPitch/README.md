# Otomad Pitch（音MAD用ピッチ補正プラグイン）

オーディオトラックに挿すと、**MIDIノートの高さに合わせて素材の音程を変える** VST3 / AU エフェクトです。
音MADで「同じ素材をメロディに合わせて音程を変える」作業用。

## 使い方
1. 素材（声・効果音など）を置いたオーディオトラックにこのプラグインを挿す
2. そのプラグインにMIDIを送る（DAWごとのやり方は下記）
3. **Root Note** に素材が元々鳴っている音程を設定（例: 素材が C4 なら C4）
4. MIDIノートを弾くと Root との差だけピッチが変わる（C4 → E4 なら +4半音）

## パラメータ
| 名前 | 内容 |
|---|---|
| Root Note | 素材の元の音程（MIDIノート。C4=60） |
| Range ± st | 変化幅の上限。初期値 18 = 上下合計 **3オクターブ**（最大 ±36 = 6オクターブ） |
| Fine (cent) | 微調整 ±100 cent |
| Glide (ms) | ノート間のポルタメント |
| Bend ± st | ピッチベンドの幅 |
| Grain (ms) | 小さい=反応が速い / 大きい=低音がきれい。声は 30〜50 目安 |
| Mix | 原音との混合（原音もレイテンシ補償済み） |
| Gate | ONで、ノートを弾いている間だけ音が出る |

- 重なったノートは後着優先（モノフォニック）。ノートを離すと最後の音程を保持。
- レイテンシは Grain の約半分。DAWに自動通知されるので遅延補償されます。

## MIDIを送る方法
- **Reaper**: トラックのFXに挿す → MIDIを別トラックから送る（センド）か、同トラックのMIDI入力を使う
- **Cubase / Studio One / Bitwig**: MIDIセンド or サイドチェーン的ルーティングでエフェクトにMIDIを送る
- **FL Studio**: Fruity Wrapper の MIDI 入力を設定
- **Ableton Live**: エフェクトにはMIDIを送れないため非対応

## ビルド方法
### A. GitHub Actions（開発環境不要・おすすめ）
1. このフォルダをGitHubのリポジトリにpush
2. Actions タブ → Build plugin の実行完了を待つ
3. Artifacts から `OtomadPitch-Windows`（or macOS）をダウンロード

### B. ローカル（CMake + C++コンパイラが必要）
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
成果物: `build/OtomadPitch_artefacts/Release/VST3/Otomad Pitch.vst3`

## インストール
- **Windows**: `Otomad Pitch.vst3` を `C:\Program Files\Common Files\VST3\` にコピー → DAWで再スキャン
- **macOS**: `~/Library/Audio/Plug-Ins/VST3/`（AUは `.../Components/`）。未署名なので
  `xattr -cr "Otomad Pitch.vst3"` を実行してください
