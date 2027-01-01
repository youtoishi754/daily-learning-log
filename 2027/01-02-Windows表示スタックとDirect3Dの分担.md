# Windows表示スタックとDirect3Dの分担

- 日付: 2027-01-02
- 分野: Windows・表示・組み込み
- きっかけ: DirectX 9の `HWND` の受け渡しから、Windows 11がモニターをどう認識しているか疑問になった

## 結論

モニターへ映像信号を出す部分そのものはDirect3Dではない。アプリの描画、デスクトップ合成、表示信号の送出、モニター内部の処理は分担されている。

```text
ゲーム・アプリ
  Direct3Dなどで自分のウィンドウ内容を描く
        ↓
DWM（Desktop Window Manager）
  ウィンドウを重ねてデスクトップ画面を合成する
        ↓
GPUのディスプレイエンジン
  完成した画面をVRAMから読み、DisplayPort/HDMI信号として送る
        ↓
モニター
  入力選択、スケーリング、パネル駆動を行う
```

UEFI画面やWindows起動画面ではDirect3Dは動いていない。UEFIのグラフィックスドライバやWindowsの基本表示ドライバがフレームバッファへ描き、GPUの表示回路がモニターへ送る。

## Windowsがモニターを認識する流れ

Windows本体の中心処理では、通常アプリが使うWinAPIが中心ではない。WinAPIは、下位の表示システムをアプリから参照・操作する窓口である。

```text
モニター
  HPD、EDID、DisplayPortの状態
        ↓
GPUカーネルドライバ
  GPUレジスタやAUXチャネルを読む
        ↓
dxgkrnl.sys
  VidPNという表示経路を管理する
        ↓
Win32k / CCD
  拡張・複製・配置・解像度・回転などを管理する
        ↓
DWM、設定アプリ、Win + P、通常アプリ
  WinAPIや内部APIで表示構成を参照・変更する
```

WDDMのドライバ側には、子デバイスの列挙、接続状態の確認、EDIDなどのデバイス記述子取得に対応するDDIがある。GPUドライバや `dxgkrnl.sys` はカーネルモードで動くため、通常の `user32.dll` のWinAPIを呼ぶのではなく、WDDM DDIやカーネル内部APIを使う。

一方、設定アプリや `Win + P` はユーザーモードなので、WinAPIまたはそれに近い内部APIで表示構成を変更する。

## Direct3D 9と `HWND`

Direct3D 9では、`CreateDevice` と `D3DPRESENT_PARAMETERS.hDeviceWindow` にウィンドウハンドルを渡す。

- `HINSTANCE` は実行ファイルのモジュールを表し、Direct3Dには渡さない
- `HWND` はWin32kが管理するウィンドウオブジェクトへの不透明な識別子であり、GPUそのもののハンドルではない
- `IDirect3D9*` や `IDirect3DDevice9*` は、ユーザーモードのCOMオブジェクトへのポインタである
- 頂点バッファやテクスチャの内部では、WDDM側のカーネルオブジェクトを指すハンドルやGPU仮想アドレスなどが保持される
- アプリへGPUの物理アドレスは渡されない

`DrawPrimitive` は、その場でGPU描画を完了させる命令ではない。Direct3DランタイムとGPUユーザーモードドライバがコマンドバッファを作り、WDDM経由で提出し、GPUがDMAで読み取って実行する。

`Present` は描画済みバックバッファを表示面へ渡す。ウィンドウモードでは通常DWMが合成し、フルスクリーンではフリップになる場合がある。

## コードで確認したこと

表示構成をアプリから読む入口として、CCD APIの `GetDisplayConfigBufferSizes`、`QueryDisplayConfig`、`DisplayConfigGetDeviceInfo` を使うCサンプルを作成した。

> **注意:** これはAPIの呼び出し方と構造体の使い方を理解するための**学習用サンプルコード**であり、実行や動作保証を目的としたものではない。Windows環境でのビルド・実行確認も行っていない。

- [query-display-config.c（学習用サンプル）](../samples/query-display-config.c)

このAPIで分かるのは、Windowsが管理している表示パスやモニター名などである。モニター内部で現在どの入力が選ばれているかまでは分からない。

## 確認できたことと推測

確認できたこと:

- CCD APIで表示パスとモニター情報を取得できる
- Direct3D 9のデバイス作成には表示先ウィンドウの `HWND` が関係する
- WDDMには表示経路と子デバイスを扱う仕組みがある

推測として整理したこと:

- Windows、NVIDIAドライバ、モニターファームウェア内部の具体的な処理順序
- DWMやドライバが表示用レジスタへ書き込む詳細
- モニター自動入力検出の状態遷移

内部ソースは公開されていないため、概念図を実物そのものとして扱わない。

## 参考資料

- [Microsoft: モード情報とパス情報との関係](https://learn.microsoft.com/ja-jp/windows-hardware/drivers/display/relationship-of-mode-information-to-path-information)
- [Microsoft: WDDM Architecture](https://learn.microsoft.com/en-us/windows-hardware/drivers/display/windows-vista-and-later-display-driver-model-architecture)
- [Microsoft: IDirect3D9::CreateDevice](https://learn.microsoft.com/en-us/windows/win32/api/d3d9/nf-d3d9-idirect3d9-createdevice)
- [DirectX9の2D描画の基本と実装方法](https://af-e.net/directx9-2d-drawing/)
- [ASCII.jp: メモリー使用量と性能を改善する7のカーネル改良](https://ascii.jp/elem/000/000/514/514598/)
- [Desktop Window Manager](http://ja.wikipedia.org/wiki/Desktop_Window_Manager)
