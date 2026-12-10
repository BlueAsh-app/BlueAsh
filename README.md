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

## Safe and light

- **Is the Windows warning a problem?** No. BlueAsh is not malware. A code-signing certificate costs money every year, so releases are not signed yet, and Windows shows an "unknown publisher" (SmartScreen) warning for unsigned apps. Choose **More info → Run anyway**. All source code is public in this repository.
- **Where do I get the real BlueAsh?** Only from [blueash.app](https://blueash.app) or this repository's [Releases](https://github.com/BlueAsh-app/BlueAsh/releases). A copy from anywhere else may have been modified. Official BlueAsh never reads game memory, so a version that claims live positions or real loot is not ours.
- **Does it cost frame rate?** Hardly. Everyday CPU use stays under 1% (about 0.4% measured on a 16-thread PC), and heavier work runs briefly on background threads.
- **Can I get banned?** BlueAsh does not open up game data files or intercept what the game exchanges with its servers. It only reads the log files games leave on your PC and looks at the screen, so we believe the ban risk is very low. It is not officially approved by the game companies, though, so whether to use it is your choice.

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

**Windows 경고가 떠도 안심하세요.** BlueAsh는 악성 프로그램이 아닙니다. 코드 서명 인증서는 매년 비용이 들어 아직 서명하지 못해 '알 수 없는 게시자' 경고가 뜨는 것이며, 소스 코드는 모두 공개돼 있습니다(추가 정보 → 실행). 평소 CPU 사용률은 1% 미만이라 게임 프레임에 거의 영향이 없습니다.

**제재 가능성은요?** 게임 데이터 파일을 뜯어보거나 게임 서버와의 통신을 가로채지 않고, 게임이 PC에 남기는 로그 파일을 읽고 화면을 볼 뿐이라 제재 가능성은 매우 낮다고 봅니다. 다만 게임사가 공식으로 허가한 프로그램은 아니므로 사용 여부는 사용자의 선택입니다.

**공식 다운로드는 두 곳뿐입니다.** [blueash.app](https://blueash.app)과 이 저장소의 [Releases](https://github.com/BlueAsh-app/BlueAsh/releases)에서만 받으세요. 다른 곳에서 받은 BlueAsh는 누군가 고친 것일 수 있습니다. 공식 BlueAsh는 게임 메모리를 읽지 않으므로, 실시간 위치나 실제 드랍템을 보여 준다는 버전은 공식이 아닙니다.

[공식 사이트에서 다운로드](https://blueash.app/) · [문제 및 기능 제안](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>简体中文 · Simplified Chinese</summary>

BlueAsh 是免费的 Windows 游戏辅助工具，可通过快捷键切换屏幕设置和浏览器音量，并提供《逃离塔科夫》地图、物价与入场提醒，以及 PUBG 地图和登机提醒。还支持手机通知、兼容游戏的 DLSS 5 设置、本地模组翻译和电脑稳定性检查。功能支持取决于游戏和设备。 新功能：与好友在塔科夫地图上一起画路线，物价卡显示以物易物/制作收益与拾取等级，PUBG 瞄准实验室（后坐力分析、射击习惯、反应测试、职业选手设置对比）和增强脚步声的声音增强，以及解释突然关机、蓝屏和游戏崩溃原因的电脑稳定性检查。

[官网下载](https://blueash.app/) · [问题与建议](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>繁體中文 · Traditional Chinese</summary>

BlueAsh 是免費的 Windows 遊戲輔助工具，可用快捷鍵切換畫面設定與瀏覽器音量，並提供《逃離塔科夫》地圖、物價和進場提醒，以及 PUBG 地圖與登機提醒。其他功能包括手機通知、相容遊戲的 DLSS 5 設定、本機模組翻譯與電腦穩定性檢查。支援情況因遊戲與設備而異。 新功能：與好友在塔科夫地圖上一起畫路線，物價卡顯示以物易物/製作收益與拾取等級，PUBG 瞄準實驗室（後座力分析、射擊習慣、反應測試、職業選手設定比較）和強化腳步聲的聲音增強，以及解釋突然關機、藍畫面與遊戲當機原因的電腦穩定性檢查。

[官方網站下載](https://blueash.app/) · [問題與建議](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>日本語 · Japanese</summary>

BlueAsh は、ゲームを快適にする無料の Windows アプリです。ホットキーで画面設定とブラウザー音量を切り替え、Escape from Tarkov のマップ・アイテム価格・レイド開始通知や、PUBG のマップ・搭乗通知を利用できます。スマートフォン通知、対応ゲーム向け DLSS 5 設定、ローカルでの MOD 翻訳、PC の安定性確認にも対応しています。機能はゲームや環境によって異なります。 新機能：フレンドとタルコフのマップにルートを一緒に描く機能、価格カードの物々交換・クラフト損益とルート等級、PUBG エイムラボ（反動分析・射撃の癖・反応速度・プロ設定比較）と足音を聞き取りやすくするサウンドブースト、突然のシャットダウン・ブルースクリーン・ゲームクラッシュの原因を説明する PC 安定性チェック。

[公式サイトからダウンロード](https://blueash.app/) · [不具合・要望](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Русский · Russian</summary>

BlueAsh — бесплатное приложение для Windows, которое помогает во время игры. Переключайте настройки экрана и громкость браузера горячей клавишей, смотрите карту и цены предметов в Escape from Tarkov, получайте уведомления о начале рейда и посадке в PUBG. Также доступны уведомления на телефон, настройки DLSS 5 для совместимых игр, локальный перевод модов и проверка стабильности ПК. Поддержка зависит от игры и оборудования. Новое: совместное рисование маршрутов на карте Tarkov с друзьями, выгода бартера и крафта и класс лута в карточке цены, Aim Lab для PUBG (анализ отдачи, привычки стрельбы, тест реакции, сравнение с профи), усиление звука шагов и проверка стабильности ПК, объясняющая внезапные выключения, синие экраны и вылеты игр.

[Скачать с официального сайта](https://blueash.app/) · [Сообщить о проблеме](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Español · Spanish</summary>

BlueAsh es una aplicación gratuita para Windows que facilita tus partidas. Cambia los ajustes de pantalla y el volumen del navegador con una tecla, consulta mapas y precios de Escape from Tarkov y recibe alertas de incursión y de embarque en PUBG. También ofrece avisos al móvil, ajustes de DLSS 5 para juegos compatibles, traducción local de mods y revisión de estabilidad del PC. Las funciones dependen del juego y del equipo. Novedades: dibujar rutas con amigos en el mapa de Tarkov, rentabilidad de trueques y fabricación y nivel de botín en la tarjeta de precio, Aim Lab para PUBG (análisis de retroceso, hábitos de disparo, pruebas de reacción y ajustes de profesionales), realce de pasos y una revisión de estabilidad que explica apagados repentinos, pantallas azules y cierres de juegos.

[Descargar desde la web oficial](https://blueash.app/) · [Problemas y sugerencias](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Português (Brasil) · Brazilian Portuguese</summary>

BlueAsh é um aplicativo gratuito para Windows que facilita suas partidas. Altere as configurações da tela e o volume do navegador com uma tecla, consulte mapas e preços de Escape from Tarkov e receba alertas de início de incursão e de embarque no PUBG. Também oferece notificações no celular, ajustes de DLSS 5 em jogos compatíveis, tradução local de mods e verificação da estabilidade do PC. Os recursos variam conforme o jogo e o equipamento. Novidades: desenhar rotas com amigos no mapa de Tarkov, lucro de trocas e fabricação e nível de loot no cartão de preço, Aim Lab para PUBG (análise de recuo, hábitos de tiro, testes de reação e configurações de profissionais), reforço de passos e uma verificação de estabilidade que explica desligamentos repentinos, telas azuis e travamentos de jogos.

[Baixar no site oficial](https://blueash.app/) · [Problemas e sugestões](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Deutsch · German</summary>

BlueAsh ist eine kostenlose Windows-App für bequemeres Spielen. Schalte Anzeigeeinstellungen und Browserlautstärke per Tastenkürzel um, nutze Karten und Gegenstandspreise für Escape from Tarkov und erhalte Raid- und PUBG-Einstiegsalarme. Dazu kommen Handybenachrichtigungen, DLSS-5-Einstellungen für kompatible Spiele, lokale Mod-Übersetzungen und eine PC-Stabilitätsprüfung. Die Unterstützung hängt von Spiel und Hardware ab. Neu: Routen gemeinsam mit Freunden auf der Tarkov-Karte zeichnen, Tausch- und Herstellungsgewinn sowie Loot-Stufe in der Preiskarte, Aim Lab für PUBG (Rückstoßanalyse, Schießgewohnheiten, Reaktionstests, Profi-Einstellungen), hörbarere Schritte per Sound Boost und eine Stabilitätsprüfung, die plötzliche Abschaltungen, Bluescreens und Spielabstürze erklärt.

[Auf der offiziellen Website herunterladen](https://blueash.app/) · [Probleme und Vorschläge](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Français · French</summary>

BlueAsh est une application gratuite pour Windows qui facilite vos parties. Modifiez les réglages d'affichage et le volume du navigateur avec un raccourci, consultez les cartes et les prix d'Escape from Tarkov et recevez des alertes de raid ou d'embarquement sur PUBG. Elle propose aussi des notifications sur téléphone, des réglages DLSS 5 pour les jeux compatibles, la traduction locale de mods et un bilan de stabilité du PC. Les fonctions varient selon le jeu et le matériel. Nouveautés : tracer des itinéraires avec des amis sur la carte de Tarkov, rentabilité des trocs et de l'artisanat et rang de butin dans la fiche de prix, Aim Lab pour PUBG (analyse du recul, habitudes de tir, tests de réaction, réglages des pros), renforcement des bruits de pas et un bilan de stabilité qui explique arrêts soudains, écrans bleus et plantages de jeux.

[Télécharger sur le site officiel](https://blueash.app/) · [Problèmes et suggestions](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Italiano · Italian</summary>

BlueAsh è un'app gratuita per Windows che rende più comode le partite. Cambia le impostazioni dello schermo e il volume del browser con un tasto, consulta mappe e prezzi di Escape from Tarkov e ricevi avvisi per i raid e l'imbarco su PUBG. Include anche notifiche sul telefono, impostazioni DLSS 5 per giochi compatibili, traduzione locale delle mod e controllo della stabilità del PC. Le funzioni dipendono dal gioco e dall'hardware. Novità: disegnare percorsi con gli amici sulla mappa di Tarkov, convenienza di baratti e crafting e grado del bottino nella scheda prezzo, Aim Lab per PUBG (analisi del rinculo, abitudini di tiro, test di reazione, impostazioni dei pro), passi più udibili con Sound Boost e un controllo di stabilità che spiega spegnimenti improvvisi, schermate blu e crash dei giochi.

[Scarica dal sito ufficiale](https://blueash.app/) · [Problemi e suggerimenti](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Polski · Polish</summary>

BlueAsh to darmowa aplikacja dla Windows, która ułatwia granie. Skrótem klawiszowym zmienisz ustawienia ekranu i głośność przeglądarki, sprawdzisz mapy oraz ceny przedmiotów w Escape from Tarkov i otrzymasz powiadomienia o rajdzie lub wejściu na pokład w PUBG. Dostępne są także alerty na telefon, ustawienia DLSS 5 dla zgodnych gier, lokalne tłumaczenie modów i kontrola stabilności komputera. Dostępność funkcji zależy od gry i sprzętu. Nowości: wspólne rysowanie tras ze znajomymi na mapie Tarkova, opłacalność wymian i craftingu oraz klasa łupu w karcie ceny, Aim Lab dla PUBG (analiza odrzutu, nawyki strzelania, testy refleksu, ustawienia profesjonalistów), lepiej słyszalne kroki dzięki Sound Boost i kontrola stabilności wyjaśniająca nagłe wyłączenia, niebieskie ekrany i awarie gier.

[Pobierz z oficjalnej strony](https://blueash.app/) · [Problemy i sugestie](https://github.com/BlueAsh-app/BlueAsh/issues)
</details>

<details>
<summary>Türkçe · Turkish</summary>

BlueAsh, oyun deneyimini kolaylaştıran ücretsiz bir Windows uygulamasıdır. Bir kısayolla ekran ayarlarını ve tarayıcı sesini değiştirin; Escape from Tarkov haritalarına ve eşya fiyatlarına bakın, baskın ve PUBG uçağa biniş uyarıları alın. Telefona bildirim, uyumlu oyunlarda DLSS 5 ayarları, yerel mod çevirisi ve bilgisayar kararlılığı kontrolü de sunar. Özellikler oyuna ve donanıma göre değişir. Yeni: Tarkov haritasında arkadaşlarla birlikte rota çizme, fiyat kartında takas ve üretim kârı ile ganimet seviyesi, PUBG için Aim Lab (geri tepme analizi, atış alışkanlıkları, tepki testleri, profesyonel ayarları), ayak seslerini öne çıkaran Sound Boost ve ani kapanmaları, mavi ekranları ve oyun çökmelerini açıklayan kararlılık kontrolü.

[Resmî siteden indir](https://blueash.app/) · [Sorun ve öneriler](https://github.com/BlueAsh-app/BlueAsh/issues)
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
