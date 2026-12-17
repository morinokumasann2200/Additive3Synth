@echo off
chcp 65001 >nul
setlocal

echo ==================================================
echo   Additive3 シンセサイザー インストーラー (Windows)
echo ==================================================
echo.

net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [お願い] VST3 プラグインをシステムフォルダへコピーするため、
    echo このファイル（Install_Windows.bat）を【右クリック】して
    echo 「管理者として実行」を選んで起動してください。
    echo.
    echo ※ DAW を使わずに単体で試す場合は、同じフォルダ内の
    echo   「Additive3.exe」をそのままダブルクリックするだけで起動できます！
    echo.
    pause
    exit /b 1
)

set "SRC_VST3=%~dp0Plugins\Additive3.vst3"
set "DST_VST3=%COMMONPROGRAMFILES%\VST3\Additive3.vst3"

if not exist "%SRC_VST3%" (
    echo エラー: Plugins\Additive3.vst3 が見つかりません。
    echo ZIP ファイルをすべて展開（解凍）してから実行してください。
    echo.
    pause
    exit /b 1
)

echo VST3 プラグインをインストールしています...
if not exist "%COMMONPROGRAMFILES%\VST3" mkdir "%COMMONPROGRAMFILES%\VST3"
xcopy /E /I /Y "%SRC_VST3%" "%DST_VST3%" >nul

echo.
echo ==================================================
echo   インストールが完了しました！
echo   配置先: %DST_VST3%
echo ==================================================
echo ・DAW を使わずにすぐ試す場合：
echo   同じフォルダ内の「Additive3.exe」をダブルクリックしてください。
echo.
echo ・DAW (Cubase / Studio One / Ableton Live / FL Studio / REAPER 等) で使う場合：
echo   DAW を起動してプラグインスキャンを実行し、「Additive3」を選択してください。
echo.
pause
