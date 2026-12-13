<div align="center">
  <img src="source/assets/blueash/blueash-app-1024.png" alt="BlueAsh" width="112">

  # BlueAsh

  **Focus on the game. Let BlueAsh handle the little things.**

  A free, open-source Windows companion for game tools, profiles and alerts.

  [![Download BlueAsh](https://img.shields.io/badge/Download-BlueAsh-345CFF?style=for-the-badge)](https://blueash.app/)
  [![GitHub Releases](https://img.shields.io/badge/GitHub-Releases-1B2433?style=for-the-badge&logo=github)](https://github.com/BlueAsh-app/BlueAsh/releases/latest)

  [Official website](https://blueash.app/) · [Report an issue](https://github.com/BlueAsh-app/BlueAsh/issues) · [Privacy](https://blueash.pages.dev/privacy.html) · [Source and license](#source-and-license)

  ![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D6)
  ![Free and open source](https://img.shields.io/badge/Free-open%20source-345CFF)
  ![13 languages](https://img.shields.io/badge/Languages-13-516079)
</div>

## What can BlueAsh do?

| | Features |
| --- | --- |
| 🎮 **Game & normal modes** | Switch NVIDIA display colour and browser volume with one hotkey; per-game profiles switch automatically when a game starts. |
| 🗺️ **Escape from Tarkov** | In-game map with extracts, quests (with guides and photos), bosses, keys and your floor; draw routes together with friends; item prices with barter/craft value and loot grade; story chapter helper; raid-start, trader-restock and AFK-disconnect alerts. |
| 🪂 **PUBG** | Plane boarding alert, fixed vehicles and secret rooms on the map, Sound Boost for footsteps (with a distance test), and Aim Lab: recoil analysis, shooting habits, reaction tests and pro player settings. |
| 🔔 **Phone alerts** | Connect your phone with a QR code for away-from-keyboard, raid, boarding, flea market sale, restock and server alerts. |
| ✨ **Apply DLSS 5** | Turn on NVIDIA DLSS 5 per game on RTX 50 cards: official DLSS 5 games get a pointer to their own switch, single-player games with DLSS get the community route (OptiScaler DLSS-NR) in one click. Presets and your own strength settings, a preview before you apply, frame limits, performance analysis, and one-button restore. |
| 🌐 **Mod translation** | Finds your installed game mods and translates their English menus and descriptions into your language with a translation AI that runs on your own graphics card: free, and nothing is sent anywhere. Games with an official translation (like The Witcher 3) keep their official terms; one button restores the original files. |
| 🛡️ **PC care** | Windows optimization with a change history you can undo, and Stability Guard, which explains sudden shutdowns, blue screens, graphics driver resets and game crashes in plain words. |
| 🧩 **More** | 13 languages, light on resources, automatic updates. |

## FAQ

> What BlueAsh never does: ✕ Read or write game memory · ✕ Modify game files or data · ✕ Aim or shoot for you · ✕ Show other players' positions or info · ✕ Intercept game server traffic

<details>
<summary><b>Is BlueAsh a cheat?</b></summary>

No. BlueAsh never reads or changes game memory, never reveals anything the game keeps hidden, and never plays for you. Everything it shows is either **already public** (price sites, wikis) or something the game **already shows on your own screen and PC**.
</details>

<details>
<summary><b>Can I get banned for using it?</b></summary>

To be honest, it is not officially approved by the game companies, so we cannot promise it is "100% safe". What anti-cheat looks for is usually **reading or writing memory, modifying game files and automating input**, and BlueAsh does none of the three. It works like screen recorders or the Discord overlay: it looks at the screen and opens ordinary windows. So far we have had no reports of anyone being banned for using BlueAsh. If you are still worried, turn off the features that show windows over the game (prices, map) and use only the alerts.
</details>

<details>
<summary><b>How does the item price work?</b></summary>

Only when you **right-click → Inspect** an item, BlueAsh captures the title of the inspect window and reads the text, just like reading a screenshot. It then looks up that name's public price on tarkov.dev. It never pulls item data out of game memory, and the captured image never leaves your PC.
</details>

<details>
<summary><b>How do the map and my position work?</b></summary>

The map pictures are the public wiki (Fandom) maps. Your position is **not live tracking.** When Tarkov takes a screenshot it writes your coordinates into the file name (a built-in game feature). Pressing the map key (M) also takes a game screenshot, and BlueAsh reads that file name to place you. The dot stays until you press M again, and other players' positions cannot be known or shown.
</details>

<details>
<summary><b>My position does not show on the map.</b></summary>

The map key (M) needs to be in the second slot of the game's screenshot key. BlueAsh adds it on first run, but it cannot change game settings while Tarkov is running, so **restart Tarkov once** for it to apply. If you put a different key in that second slot yourself, change it to M. Labyrinth, Icebreaker and Terminal do not support positions yet. If it still does not work, tell us with 'Send a problem or idea' in the app.
</details>

<details>
<summary><b>Prices and the map don't show over the game.</b></summary>

When a game runs in **true fullscreen**, Windows cannot show other programs' windows on top of it, and that goes for things like the Discord overlay too. Switch the game's display mode to **borderless (windowed fullscreen)**. If you let BlueAsh do it, it switches the setting for you while the game is closed. On most PCs the performance difference is hard to notice.
</details>

<details>
<summary><b>Do I need to run it as administrator?</b></summary>

If you run the game **as administrator**, BlueAsh needs administrator rights too. For security, Windows hides the keyboard and mouse input of an elevated game from ordinary programs, so BlueAsh could not notice the map key or your inspect clicks. When BlueAsh detects this it asks you and restarts itself as administrator. It does exactly the same things either way, and if you run the game normally, BlueAsh runs fine without administrator rights.
</details>

<details>
<summary><b>Does it change game files?</b></summary>

It never touches the game's program or data files. It only changes **two game settings files**, after asking you once, and only while the game is closed: adding the map key to the screenshot key (Control.ini), and switching fullscreen to borderless so the price and map windows can show over the game (Graphics.ini). These are the same values you would pick in the game's own settings menu, and the original is backed up first.
</details>

<details>
<summary><b>Why do antivirus or Windows warn about it?</b></summary>

It is a new program without a code-signing certificate, so Windows SmartScreen and some antivirus tools flag it as 'not commonly downloaded'. All of the source code is public on GitHub, and we are asking antivirus vendors to clear the false positives. The only official downloads are **this site and GitHub Release**, so do not use copies from anywhere else.
</details>

<details>
<summary><b>Does it collect my data?</b></summary>

It never sends your game account, password, chat or game screen. It sends only **anonymous usage statistics** such as an install number, the version and the features used, and you can turn that off in Settings. The privacy page has the details.
</details>

<details>
<summary><b>Where do I report a bug or send a suggestion?</b></summary>

Click the **bug icon**, the third of the **four icons at the bottom left** of the BlueAsh window (coffee · gear · bug · power). It opens "Send feedback" for both bug reports and ideas, with up to 3 pictures. Leave "diagnostic info" on and the error log BlueAsh kept is sent with it, so the cause is found much faster. Leave a contact and you get an answer by email.
</details>

## Safe and light

- **Where do I get the real BlueAsh?** Only from [blueash.app](https://blueash.app) or this repository's [Releases](https://github.com/BlueAsh-app/BlueAsh/releases). A copy from anywhere else may have been modified. Official BlueAsh never reads game memory, so a version that claims live positions or real loot is not ours.
- **Does it cost frame rate?** Hardly. Everyday CPU use stays under 1% (about 0.4% measured on a 16-thread PC), and heavier work runs briefly on background threads.

Features, automatic detection and compatibility differ by game and configuration. Some tools use game logs, screen capture or OCR; BlueAsh never reads or changes game memory. For online games, check the game's current rules before using third-party tools. BlueAsh is not affiliated with or endorsed by game publishers or NVIDIA.

## See BlueAsh in action

### Escape from Tarkov

Open the in-game map to see extracts, quest locations and bosses, and draw routes with your squad. Inspecting an item shows its price, what it is worth per slot and whether trading or crafting beats selling.

<img src="https://blueash.app/kofi/tarkov-share.png" alt="Tarkov map shared with friends, with drawn routes and squad members" width="850">

### PUBG Aim Lab

Press a key in PUBG's training mode, fire a few magazines and get a vertical sensitivity suggestion, a breakdown of your shooting habits and a comparison with pro players.

<img src="https://blueash.app/kofi/aim-home.png" alt="BlueAsh Aim Lab with recoil analysis, reaction test and recent matches" width="850">
<img src="https://blueash.app/kofi/aim-habits.png" alt="Aim Lab shooting habits: pull curve and habits to fix" width="850">

### Sound Boost

Make footsteps easier to hear without making gunshots louder than the game made them, and test the result at different distances.

<img src="https://blueash.app/kofi/pubg-sound.png" alt="Sound Boost presets and frequency graph" width="850">

### Apply DLSS 5

Pick a game from the carousel and turn on NVIDIA DLSS 5 for it (RTX 50 series).

- **One click per game** — official DLSS 5 games get a pointer to their in-game switch; single-player games that already have DLSS get the community route (OptiScaler DLSS-NR) installed in one click.
- **Presets and strength** — Balanced, Realistic and Cinematic, or your own preset with strength, colour, structure and tone.
- **See it before you apply** — an estimated preview, the live game screen, and a saved shot side by side with a draggable divider.
- **Safe to undo** — every changed file is backed up and restored with one button. Only the NVIDIA-signed DLSS 5 runtime is used, and anti-cheat games are left out.

<img src="https://blueash.app/kofi/dlss.png" alt="Apply DLSS 5: choosing a game from the carousel" width="850">

### Mod translation

Read your game mods in your own language.

- **Finds your mods** — scans game folders and Vortex install records and lists only mods with text to translate.
- **Free, on this PC** — a translation AI is downloaded once and runs on your graphics card; no text is sent to a server and nothing costs money.
- **Official game terms** — games with an official translation, like The Witcher 3, reuse matching official lines, and items and places keep their official names.
- **Back to the original** — changed files are backed up and restored with one button; files a mod update changed in the meantime are left alone.

<img src="https://blueash.app/kofi/mods.png" alt="Mod translation: The Witcher 3 mods with lines to translate" width="850">

### Optimization and stability

<img src="https://blueash.app/kofi/stability.png" alt="Stability Guard explaining a shutdown with suspected causes and first steps" width="850">

<sub>Screenshots from BlueAsh 2.28–2.35; screens and available features may change.</sub>

## Get started

1. Visit **[blueash.app](https://blueash.app/)** or [GitHub Releases](https://github.com/BlueAsh-app/BlueAsh/releases/latest).
2. Download and run the Windows installer, **BlueAsh-Setup-<version>.exe**.
3. Choose your language and explore **Dashboard**, **Game tools**, **Apply DLSS 5** and **PC stability**.

Available for Windows 10/11, 64-bit. NVIDIA display controls and graphics features require compatible hardware. See the [privacy policy](https://blueash.pages.dev/privacy.html) for information about updates, anonymous usage statistics and connected features.

## 🌐 Choose your language

<details>
<summary>한국어 · Korean</summary>

BlueAsh는 게임을 더 편하게 만들어 주는 무료 Windows 프로그램입니다. 단축키로 화면 색감과 브라우저 볼륨을 바꾸고, 타르코프 지도·시세·레이드 알림과 배그 지도·탑승 알림을 이용할 수 있습니다. 휴대폰 알림, Windows 최적화와 PC 안정성 확인도 제공합니다. **DLSS 5 적용**: RTX 50에서 게임마다 DLSS 5를 켜고(공식 지원 게임은 켜는 곳 안내, DLSS가 있는 싱글플레이 게임은 OptiScaler DLSS-NR을 클릭 한 번으로), 프리셋·강도 조절·적용 전 미리보기·원본 복구까지 합니다. **모드 번역**: 설치한 모드의 영어 메뉴와 설명을 내 그래픽카드로 도는 번역 AI가 무료로 번역하고(글은 밖으로 나가지 않음), 위쳐 3처럼 공식 번역이 있는 게임은 공식 용어를 그대로 씁니다. 버튼 하나로 원본으로 돌아갑니다. 게임과 환경에 따라 지원 기능이 다릅니다. 새로 추가된 기능: 친구와 타르코프 지도에 동선 같이 그리기, 시세 카드의 물물교환·제작 이득과 루팅 등급, 배그 에임랩(반동 분석·사격 습관·반응 속도·프로 설정 비교)과 발소리를 키우는 사운드 부스트, 갑자기 꺼짐·블루스크린·게임 충돌 원인을 알려 주는 PC 안정성(스테이블 가드), 상인 재입고·잠수 종료 알림, 건물 안 층 표시.

**자주 묻는 질문**

> BlueAsh가 하지 않는 일: ✕ 게임 메모리 읽기·쓰기 · ✕ 게임 파일·데이터 변조 · ✕ 대신 조준·사격하는 입력 · ✕ 다른 플레이어 위치·정보 · ✕ 게임 서버 통신 가로채기

<details>
<summary><b>BlueAsh는 핵인가요?</b></summary>

아닙니다. BlueAsh는 게임 메모리를 읽거나 바꾸지 않고, 게임이 숨긴 정보를 꺼내 보여 주지 않으며, 대신 조작하지도 않습니다. 보여 주는 정보는 시세 사이트·위키처럼 **이미 공개된 정보**이거나, 게임이 **내 화면과 내 PC에 이미 보여 준 정보**뿐입니다.
</details>

<details>
<summary><b>사용하면 제재를 받나요?</b></summary>

솔직하게 말씀드리면, 게임사가 공식으로 허가한 프로그램은 아니어서 "절대 안전"이라고 약속드릴 수는 없습니다. 다만 안티치트가 잡아내는 것은 보통 **메모리 읽기·쓰기, 게임 파일 변조, 입력 자동화**이고, BlueAsh는 이 셋을 하지 않습니다. 화면 녹화 프로그램이나 디스코드 오버레이처럼 화면을 보고 일반 창을 띄우는 방식입니다. 지금까지 BlueAsh 사용으로 제재를 받았다는 제보는 받지 못했습니다. 그래도 걱정되시면 게임 위에 창을 띄우는 기능(시세·지도)은 끄고 알림 기능만 쓰셔도 됩니다.
</details>

<details>
<summary><b>아이템 시세는 어떻게 알아내나요?</b></summary>

아이템을 **우클릭 → 조사**했을 때만, 열린 상세보기 창의 제목 부분을 캡처해 글자를 읽습니다. 스크린샷을 찍어 글자를 읽는 것과 같습니다. 읽은 이름으로 tarkov.dev에 공개된 가격을 찾아 보여 줍니다. 게임 메모리에서 아이템 정보를 꺼내는 방식이 아니며, 캡처한 화면은 PC 밖으로 보내지 않습니다.
</details>

<details>
<summary><b>지도와 내 위치는 어떻게 나오나요?</b></summary>

지도 그림은 공개 위키(Fandom) 지도입니다. 내 위치는 **실시간 추적이 아닙니다.** 타르코프는 스크린샷을 찍을 때 그 순간의 좌표를 파일 이름에 적어 두는데(게임 자체 기능), 지도 키(M)를 누르면 게임 스크린샷이 함께 찍히고 BlueAsh가 그 파일 이름을 읽어 위치를 표시합니다. 다음에 M을 누를 때까지 점은 그대로이고, 다른 플레이어의 위치는 알 수도 보여 줄 수도 없습니다.
</details>

<details>
<summary><b>지도에 내 위치가 안 나와요.</b></summary>

지도 키(M)가 게임 스크린샷 키의 두 번째 칸에 들어가 있어야 합니다. BlueAsh가 처음 실행될 때 자동으로 넣어 드리지만, 타르코프가 켜져 있는 동안에는 게임 설정을 바꿀 수 없어서 **타르코프를 한 번 껐다 켜야** 적용됩니다. 두 번째 칸에 다른 키를 직접 넣어 두셨다면 그 칸을 M으로 바꿔 주세요. 미궁·아이스브레이커·터미널 지도는 아직 위치 표시를 지원하지 않습니다. 그래도 안 되면 앱의 '문제·건의 보내기'로 알려 주세요.
</details>

<details>
<summary><b>시세·지도가 게임 위에 안 보여요.</b></summary>

게임이 **진짜 전체화면**이면 Windows는 다른 프로그램의 창을 게임 위에 띄울 수 없습니다. 디스코드 오버레이 같은 다른 프로그램도 마찬가지입니다. 게임 설정에서 화면 모드를 **전체 창(테두리 없는 창)**으로 바꾸시면 됩니다. BlueAsh에 맡기시면 게임이 꺼져 있을 때 자동으로 바꿔 드립니다. 대부분의 PC에서 체감 성능 차이는 거의 없습니다.
</details>

<details>
<summary><b>관리자 권한으로 실행해야 하나요?</b></summary>

게임을 **관리자 권한**으로 실행하고 계시면 BlueAsh도 관리자 권한이어야 합니다. Windows는 보안을 위해 관리자 권한으로 켜진 게임의 키보드·마우스 입력을 일반 프로그램에게 보여 주지 않기 때문에, 지도 키나 시세 클릭을 알아챌 수 없습니다. BlueAsh가 이를 알아채면 확인 창을 띄워 관리자 권한으로 다시 켭니다. 관리자 권한이 되어도 하는 일은 똑같고, 게임을 일반 권한으로 실행하시면 BlueAsh도 일반 권한으로 충분합니다.
</details>

<details>
<summary><b>게임 파일을 바꾸나요?</b></summary>

게임 실행 파일과 데이터는 건드리지 않습니다. 바꾸는 것은 게임 **설정 파일 두 가지**뿐이며, 처음 한 번 물어본 뒤에, 게임이 꺼져 있을 때만 바꿉니다. 스크린샷 키에 지도 키를 추가하는 것(Control.ini)과, 시세·지도 창이 게임 위에 보이도록 전체화면을 전체 창 모드로 바꾸는 것(Graphics.ini)입니다. 게임 설정 메뉴에서 직접 고르는 것과 같은 값이고, 바꾸기 전에 원본을 백업해 둡니다.
</details>

<details>
<summary><b>왜 백신이나 Windows가 경고하나요?</b></summary>

코드 서명 인증서가 없는 새 프로그램이라 Windows SmartScreen과 일부 백신이 '잘 알려지지 않은 프로그램'으로 경고합니다. 소스 코드는 GitHub에 모두 공개되어 있고, 백신 회사에 오탐 해제를 요청하고 있습니다. 공식 다운로드는 **이 사이트와 GitHub Release 두 곳뿐**이니 다른 곳에서 받은 파일은 쓰지 마세요.
</details>

<details>
<summary><b>내 정보를 가져가나요?</b></summary>

게임 계정, 비밀번호, 채팅, 게임 화면은 보내지 않습니다. 보내는 것은 설치 번호·버전·쓴 기능 같은 **익명 사용 통계**뿐이며, 설정에서 끌 수 있습니다. 자세한 내용은 개인정보 안내에 적어 두었습니다.
</details>

<details>
<summary><b>버그 제보나 건의는 어디서 하나요?</b></summary>

BlueAsh 창 **왼쪽 아래 아이콘 4개**(커피 · 톱니바퀴 · 벌레 · 전원) 중 세 번째 **벌레 아이콘**을 누르면 ‘문제·건의 보내기’ 화면이 열립니다. 버그 제보와 기능 건의 모두 여기서 보내실 수 있고, 사진 3장까지 첨부할 수 있습니다. ‘진단 정보’를 켜 두면 BlueAsh가 기록한 오류 정보가 함께 전달되어 원인을 훨씬 빨리 찾을 수 있습니다. 연락처를 남기시면 메일로 답장해 드립니다.
</details>

**공식 다운로드는 두 곳뿐입니다.** [blueash.app](https://blueash.app)과 이 저장소의 [Releases](https://github.com/BlueAsh-app/BlueAsh/releases)에서만 받으세요. 다른 곳에서 받은 BlueAsh는 누군가 고친 것일 수 있습니다. 공식 BlueAsh는 게임 메모리를 읽지 않으므로, 실시간 위치나 실제 드랍템을 보여 준다는 버전은 공식이 아닙니다.

[공식 사이트에서 다운로드](https://blueash.app/) · [문제 및 기능 제안](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>简体中文 · Simplified Chinese</summary>

BlueAsh 是免费的 Windows 游戏辅助工具，可通过快捷键切换屏幕设置和浏览器音量，并提供《逃离塔科夫》地图、物价与入场提醒，以及 PUBG 地图和登机提醒。还支持手机通知、兼容游戏的 DLSS 5 设置、本地模组翻译和电脑稳定性检查。功能支持取决于游戏和设备。 新功能：与好友在塔科夫地图上一起画路线，物价卡显示以物易物/制作收益与拾取等级，PUBG 瞄准实验室（后坐力分析、射击习惯、反应测试、职业选手设置对比）和增强脚步声的声音增强，以及解释突然关机、蓝屏和游戏崩溃原因的电脑稳定性检查。

[官网下载](https://blueash.app/) · [问题与建议](https://github.com/BlueAsh-app/BlueAsh/issues)

[常见问题 · BlueAsh 会做什么、绝不会做什么，都如实写在这里。](https://blueash.app/?lang=zh-CN#faq)
</details>

<details>
<summary>繁體中文 · Traditional Chinese</summary>

BlueAsh 是免費的 Windows 遊戲輔助工具，可用快捷鍵切換畫面設定與瀏覽器音量，並提供《逃離塔科夫》地圖、物價和進場提醒，以及 PUBG 地圖與登機提醒。其他功能包括手機通知、相容遊戲的 DLSS 5 設定、本機模組翻譯與電腦穩定性檢查。支援情況因遊戲與設備而異。 新功能：與好友在塔科夫地圖上一起畫路線，物價卡顯示以物易物/製作收益與拾取等級，PUBG 瞄準實驗室（後座力分析、射擊習慣、反應測試、職業選手設定比較）和強化腳步聲的聲音增強，以及解釋突然關機、藍畫面與遊戲當機原因的電腦穩定性檢查。

[官方網站下載](https://blueash.app/) · [問題與建議](https://github.com/BlueAsh-app/BlueAsh/issues)

[常見問題 · BlueAsh 會做什麼、絕不會做什麼，都如實寫在這裡。](https://blueash.app/?lang=zh-TW#faq)
</details>

<details>
<summary>日本語 · Japanese</summary>

BlueAsh は、ゲームを快適にする無料の Windows アプリです。ホットキーで画面設定とブラウザー音量を切り替え、Escape from Tarkov のマップ・アイテム価格・レイド開始通知や、PUBG のマップ・搭乗通知を利用できます。スマートフォン通知、対応ゲーム向け DLSS 5 設定、ローカルでの MOD 翻訳、PC の安定性確認にも対応しています。機能はゲームや環境によって異なります。 新機能：フレンドとタルコフのマップにルートを一緒に描く機能、価格カードの物々交換・クラフト損益とルート等級、PUBG エイムラボ（反動分析・射撃の癖・反応速度・プロ設定比較）と足音を聞き取りやすくするサウンドブースト、突然のシャットダウン・ブルースクリーン・ゲームクラッシュの原因を説明する PC 安定性チェック。

[公式サイトからダウンロード](https://blueash.app/) · [不具合・要望](https://github.com/BlueAsh-app/BlueAsh/issues)

[よくある質問 · BlueAsh がすること・しないことを、包み隠さず書きました。](https://blueash.app/?lang=ja#faq)
</details>

<details>
<summary>Русский · Russian</summary>

BlueAsh — бесплатное приложение для Windows, которое помогает во время игры. Переключайте настройки экрана и громкость браузера горячей клавишей, смотрите карту и цены предметов в Escape from Tarkov, получайте уведомления о начале рейда и посадке в PUBG. Также доступны уведомления на телефон, настройки DLSS 5 для совместимых игр, локальный перевод модов и проверка стабильности ПК. Поддержка зависит от игры и оборудования. Новое: совместное рисование маршрутов на карте Tarkov с друзьями, выгода бартера и крафта и класс лута в карточке цены, Aim Lab для PUBG (анализ отдачи, привычки стрельбы, тест реакции, сравнение с профи), усиление звука шагов и проверка стабильности ПК, объясняющая внезапные выключения, синие экраны и вылеты игр.

[Скачать с официального сайта](https://blueash.app/) · [Сообщить о проблеме](https://github.com/BlueAsh-app/BlueAsh/issues)

[Частые вопросы · Что BlueAsh делает и чего не делает никогда — без недомолвок.](https://blueash.app/?lang=ru#faq)
</details>

<details>
<summary>Español · Spanish</summary>

BlueAsh es una aplicación gratuita para Windows que facilita tus partidas. Cambia los ajustes de pantalla y el volumen del navegador con una tecla, consulta mapas y precios de Escape from Tarkov y recibe alertas de incursión y de embarque en PUBG. También ofrece avisos al móvil, ajustes de DLSS 5 para juegos compatibles, traducción local de mods y revisión de estabilidad del PC. Las funciones dependen del juego y del equipo. Novedades: dibujar rutas con amigos en el mapa de Tarkov, rentabilidad de trueques y fabricación y nivel de botín en la tarjeta de precio, Aim Lab para PUBG (análisis de retroceso, hábitos de disparo, pruebas de reacción y ajustes de profesionales), realce de pasos y una revisión de estabilidad que explica apagados repentinos, pantallas azules y cierres de juegos.

[Descargar desde la web oficial](https://blueash.app/) · [Problemas y sugerencias](https://github.com/BlueAsh-app/BlueAsh/issues)

[Preguntas frecuentes · Lo que BlueAsh hace y lo que nunca hace, explicado con claridad.](https://blueash.app/?lang=es#faq)
</details>

<details>
<summary>Português (Brasil) · Brazilian Portuguese</summary>

BlueAsh é um aplicativo gratuito para Windows que facilita suas partidas. Altere as configurações da tela e o volume do navegador com uma tecla, consulte mapas e preços de Escape from Tarkov e receba alertas de início de incursão e de embarque no PUBG. Também oferece notificações no celular, ajustes de DLSS 5 em jogos compatíveis, tradução local de mods e verificação da estabilidade do PC. Os recursos variam conforme o jogo e o equipamento. Novidades: desenhar rotas com amigos no mapa de Tarkov, lucro de trocas e fabricação e nível de loot no cartão de preço, Aim Lab para PUBG (análise de recuo, hábitos de tiro, testes de reação e configurações de profissionais), reforço de passos e uma verificação de estabilidade que explica desligamentos repentinos, telas azuis e travamentos de jogos.

[Baixar no site oficial](https://blueash.app/) · [Problemas e sugestões](https://github.com/BlueAsh-app/BlueAsh/issues)

[Perguntas frequentes · O que o BlueAsh faz, e o que ele nunca faz, explicado com clareza.](https://blueash.app/?lang=pt-BR#faq)
</details>

<details>
<summary>Deutsch · German</summary>

BlueAsh ist eine kostenlose Windows-App für bequemeres Spielen. Schalte Anzeigeeinstellungen und Browserlautstärke per Tastenkürzel um, nutze Karten und Gegenstandspreise für Escape from Tarkov und erhalte Raid- und PUBG-Einstiegsalarme. Dazu kommen Handybenachrichtigungen, DLSS-5-Einstellungen für kompatible Spiele, lokale Mod-Übersetzungen und eine PC-Stabilitätsprüfung. Die Unterstützung hängt von Spiel und Hardware ab. Neu: Routen gemeinsam mit Freunden auf der Tarkov-Karte zeichnen, Tausch- und Herstellungsgewinn sowie Loot-Stufe in der Preiskarte, Aim Lab für PUBG (Rückstoßanalyse, Schießgewohnheiten, Reaktionstests, Profi-Einstellungen), hörbarere Schritte per Sound Boost und eine Stabilitätsprüfung, die plötzliche Abschaltungen, Bluescreens und Spielabstürze erklärt.

[Auf der offiziellen Website herunterladen](https://blueash.app/) · [Probleme und Vorschläge](https://github.com/BlueAsh-app/BlueAsh/issues)

[FAQ · Was BlueAsh tut – und was es nie tut – offen aufgeschrieben.](https://blueash.app/?lang=de#faq)
</details>

<details>
<summary>Français · French</summary>

BlueAsh est une application gratuite pour Windows qui facilite vos parties. Modifiez les réglages d'affichage et le volume du navigateur avec un raccourci, consultez les cartes et les prix d'Escape from Tarkov et recevez des alertes de raid ou d'embarquement sur PUBG. Elle propose aussi des notifications sur téléphone, des réglages DLSS 5 pour les jeux compatibles, la traduction locale de mods et un bilan de stabilité du PC. Les fonctions varient selon le jeu et le matériel. Nouveautés : tracer des itinéraires avec des amis sur la carte de Tarkov, rentabilité des trocs et de l'artisanat et rang de butin dans la fiche de prix, Aim Lab pour PUBG (analyse du recul, habitudes de tir, tests de réaction, réglages des pros), renforcement des bruits de pas et un bilan de stabilité qui explique arrêts soudains, écrans bleus et plantages de jeux.

[Télécharger sur le site officiel](https://blueash.app/) · [Problèmes et suggestions](https://github.com/BlueAsh-app/BlueAsh/issues)

[FAQ · Ce que BlueAsh fait, et ce qu'il ne fait jamais, écrit en toute transparence.](https://blueash.app/?lang=fr#faq)
</details>

<details>
<summary>Italiano · Italian</summary>

BlueAsh è un'app gratuita per Windows che rende più comode le partite. Cambia le impostazioni dello schermo e il volume del browser con un tasto, consulta mappe e prezzi di Escape from Tarkov e ricevi avvisi per i raid e l'imbarco su PUBG. Include anche notifiche sul telefono, impostazioni DLSS 5 per giochi compatibili, traduzione locale delle mod e controllo della stabilità del PC. Le funzioni dipendono dal gioco e dall'hardware. Novità: disegnare percorsi con gli amici sulla mappa di Tarkov, convenienza di baratti e crafting e grado del bottino nella scheda prezzo, Aim Lab per PUBG (analisi del rinculo, abitudini di tiro, test di reazione, impostazioni dei pro), passi più udibili con Sound Boost e un controllo di stabilità che spiega spegnimenti improvvisi, schermate blu e crash dei giochi.

[Scarica dal sito ufficiale](https://blueash.app/) · [Problemi e suggerimenti](https://github.com/BlueAsh-app/BlueAsh/issues)

[Domande frequenti · Cosa fa BlueAsh e cosa non fa mai, scritto in modo trasparente.](https://blueash.app/?lang=it#faq)
</details>

<details>
<summary>Polski · Polish</summary>

BlueAsh to darmowa aplikacja dla Windows, która ułatwia granie. Skrótem klawiszowym zmienisz ustawienia ekranu i głośność przeglądarki, sprawdzisz mapy oraz ceny przedmiotów w Escape from Tarkov i otrzymasz powiadomienia o rajdzie lub wejściu na pokład w PUBG. Dostępne są także alerty na telefon, ustawienia DLSS 5 dla zgodnych gier, lokalne tłumaczenie modów i kontrola stabilności komputera. Dostępność funkcji zależy od gry i sprzętu. Nowości: wspólne rysowanie tras ze znajomymi na mapie Tarkova, opłacalność wymian i craftingu oraz klasa łupu w karcie ceny, Aim Lab dla PUBG (analiza odrzutu, nawyki strzelania, testy refleksu, ustawienia profesjonalistów), lepiej słyszalne kroki dzięki Sound Boost i kontrola stabilności wyjaśniająca nagłe wyłączenia, niebieskie ekrany i awarie gier.

[Pobierz z oficjalnej strony](https://blueash.app/) · [Problemy i sugestie](https://github.com/BlueAsh-app/BlueAsh/issues)

[Częste pytania · Co BlueAsh robi, a czego nigdy nie robi — opisane bez niedomówień.](https://blueash.app/?lang=pl#faq)
</details>

<details>
<summary>Türkçe · Turkish</summary>

BlueAsh, oyun deneyimini kolaylaştıran ücretsiz bir Windows uygulamasıdır. Bir kısayolla ekran ayarlarını ve tarayıcı sesini değiştirin; Escape from Tarkov haritalarına ve eşya fiyatlarına bakın, baskın ve PUBG uçağa biniş uyarıları alın. Telefona bildirim, uyumlu oyunlarda DLSS 5 ayarları, yerel mod çevirisi ve bilgisayar kararlılığı kontrolü de sunar. Özellikler oyuna ve donanıma göre değişir. Yeni: Tarkov haritasında arkadaşlarla birlikte rota çizme, fiyat kartında takas ve üretim kârı ile ganimet seviyesi, PUBG için Aim Lab (geri tepme analizi, atış alışkanlıkları, tepki testleri, profesyonel ayarları), ayak seslerini öne çıkaran Sound Boost ve ani kapanmaları, mavi ekranları ve oyun çökmelerini açıklayan kararlılık kontrolü.

[Resmî siteden indir](https://blueash.app/) · [Sorun ve öneriler](https://github.com/BlueAsh-app/BlueAsh/issues)

[Sık sorulan sorular · BlueAsh'in ne yaptığı ve asla ne yapmadığı, açıkça yazıldı.](https://blueash.app/?lang=tr#faq)
</details>

## Source and license

BlueAsh is licensed under [GPL-3.0-or-later](LICENSE.txt) and includes code adapted from [nvBrightness](https://github.com/pbatard/nvBrightness). See [NOTICE.txt](NOTICE.txt) for third-party components and [build instructions](source/BUILDING.txt) for building on Windows.

Some game data is distributed separately and fetched as a verified data pack; see [source/datapack_id.h](source/datapack_id.h) and NOTICE. Source code archives are for developers; use the installer to install the app.

Releases are currently unsigned. See the [code-signing policy](https://blueash.pages.dev/code-signing.html) for the current status.

---

<div align="center">
  Made for the little things that interrupt your game.<br>
  <a href="https://blueash.app/">blueash.app</a> · <a href="https://github.com/BlueAsh-app/BlueAsh/issues">Feedback &amp; support</a>
</div>
