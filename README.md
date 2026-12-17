# Additive3Synth

3オシレーター加算方式シンセサイザー（macOS AU / VST3 / Standalone & Windows VST3 / Standalone 対応）

## macOS でのビルド（Apple Silicon）

```zsh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Additive3Synth_AU Additive3Synth_VST3 Additive3Synth_Standalone --parallel 8
```

生成物：
- `build/Additive3Synth_artefacts/Release/AU/Additive3.component` → `~/Library/Audio/Plug-Ins/Components/`
- `build/Additive3Synth_artefacts/Release/VST3/Additive3.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
- `build/Additive3Synth_artefacts/Release/Standalone/Additive3.app`

---

## Windows でのビルド方法（x64）

macOS 上では Windows 用の `.vst3` / `.exe` バイナリを直接生成できないため、以下のどちらかでビルドします。

### 方法 A：Windows PC 上でビルドする
1. [Visual Studio Community](https://visualstudio.microsoft.com/ja/)（「C++ によるデスクトップ開発」ワークロードを選択）と [CMake](https://cmake.org/download/) をインストールする。
2. この `Additive3Synth` フォルダを Windows PC へコピーし、コマンドプロンプトまたは PowerShell で以下を実行する：
   ```powershell
   cmake -S . -B build
   cmake --build build --config Release --target Additive3Synth_VST3 Additive3Synth_Standalone --parallel
   ```
3. 生成されたファイルを所定のフォルダにコピーする：
   - `build\Additive3Synth_artefacts\Release\VST3\Additive3.vst3` → `C:\Program Files\Common Files\VST3\`
   - `build\Additive3Synth_artefacts\Release\Standalone\Additive3.exe`（単体起動用）

### 方法 B：GitHub Actions でクラウドビルドする（Windows PC 不要）
1. このプロジェクトを GitHub リポジトリに push すると、`.github/workflows/build.yml` が自動実行されます。
2. Actions 画面から Windows 版（`Additive3-Windows-x64`）の `.vst3` と `.exe` をダウンロードできます。
