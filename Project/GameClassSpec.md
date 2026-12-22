# Game フォルダ クラス仕様書

最終更新: 2026-11-16

`Game/` 以下の各クラスについて、「何ができるか」「外から何を呼べるか」「中でどう動いているか」をまとめる。
エンジン側（`Engine/`）のクラスは対象外（Game のために追加したものだけ、使う側の項目で触れる）。

---

## 目次

1. [全体構成](#1-全体構成)
2. [systems（シーン管理）](#2-systemsシーン管理)
3. [scenes（シーン）](#3-scenesシーン)
4. [Title（ステージ開始演出）](#4-titleステージ開始演出)
5. [objects（ゲームオブジェクト）](#5-objectsゲームオブジェクト)
6. [Camera（カメラ）](#6-cameraカメラ)
7. [UI](#7-ui)
8. [Editor（配置エディター）](#8-editor配置エディター)
9. [保存ファイル一覧](#9-保存ファイル一覧)
10. [操作キー一覧](#10-操作キー一覧)

---

## 1. 全体構成

```
Game/
├── systems/   シーンの生成・切り替えの仕組みと、シーンをまたいで残す値（GameContext）
│   └── transition/  画面を覆う演出（SceneTransition）の見た目（1 種類 1 クラス）
├── scenes/    GameScene（本編）、ClearScene、GameOverScene
├── Title/     GameScene 内で動くステージ開始演出（タイトル → 回り込み → スタート台で準備 → 出発ゲート → レールへ乗り込む）と、クリア後にスタート台へ戻る大ジャンプ（ReturnJump）
│   └── Departure/  スタート台からレールへ移るときの出発の演出（1 種類 1 クラス）
├── objects/   Player / PlayerBulletManager / TargetManager / GoalTarget / Boss / MidBoss / Enemy / EnemyManager / EnemyBulletPool / Ground / Sun / StartPlatform / InkEffectManager / ComboCounter / StageResult / StageInfo / StageProgress / ContinuePoint
├── Camera/    RailCamera（プレイ用カメラ）/ DebugTopCamera（俯瞰デバッグカメラ）/ ScreenImpact（ヒットストップ・画面の揺れ）/ CameraPose（演出のカメラの補間）
├── UI/        Reticle（画面中央のレティクル）/ StageHUD（残機・的の数・連鎖数）/ StageClearUI（「STAGE CLEAR!」）/ BossHpGauge（ボスの体力ゲージ）/ SpeedLines（スピード線）/ DamageInkEffect（体力を画面の縁のインクで表現）/ HelpOverlay（H キーで開く操作説明）
└── Editor/    RailEditor / TargetEditor / EnemyEditor（Editモード中の配置ツール）/ EditHistory・EditorDocumentManager（Undo/Redo と保存の管理）/ EditorPicking（Scene ビューでのマウス選択）
```

- 処理の多いクラス（GameScene・RailEditor・TargetEditor・StartPlatform）は、ヘッダーは 1 つのまま、`.cpp` を役割ごとのファイルに分けている（`クラス名` + 役割の名前。例: `RailEditorDraw.cpp`）。どのファイルに何があるかは各クラスの項目の表を参照。分けたファイルだけで共有する定数・関数は `クラス名Internal.h` に置き、ほかのクラスからは読み込まない。
- エンジン側（`Engine/`）のクラス・関数は `namespace Engine` に入っている。`Game/` のヘッダーでは `Engine::` を付けて書き、`.cpp` では `using namespace Engine;` を使う。この仕様書では `Engine::` を省いて書く。

### シーンの流れ

```
起動 ─→ GAME ─(最後のステージのボスを倒す)─→ CLEAR ─(SPACE)─→ GAME
          │
          └─(落下・体力0で残機が0)─→ GAMEOVER ─(コンティニュー / タイトルへ を選んで SPACE)─→ GAME
```

- ステージ 1〜3 のゴールの的を壊したときは、シーンを切り替えず、大ジャンプでスタート台へ戻って GAME の中で始め直す（`ReturnJump`）。
- CLEAR へ移るのは、最後のステージ（ステージ4）のボスを倒したときだけ（`GameScene::StartBossDefeat()` → `UpdateStageClear()`）。

- タイトルは独立したシーンではなく、GameScene の中の開始演出（`StartSequence`）として表示する。
- GAME へ切り替わるたびに GameScene が作り直され、Play モードならタイトルから始まる。ゲームオーバー画面でコンティニューを選んだときだけ、タイトル・スタート台を飛ばして最後に通ったチェックポイントから始まる（`ContinuePoint`）。
- ESC キーでいつでもゲームを終了する（`Framework::Update()`）。

### Edit モードと Play モード

エンジン側の `EditorContext` が持つモード。起動時は Edit モードで、画面上部の Play / Stop ボタンで切り替える。

| モード | GameScene の動き |
| --- | --- |
| Edit | ゲームは静止する。各エディターのパネルが表示され、レール・的・敵を配置できる |
| Play | 入った瞬間に `ResetPlayState()` で初期化し（プレイヤーはスタート台の上に立つ）、開始演出をタイトルから始める。編集パネルは隠れる |

---

## 2. systems（シーン管理）

### BaseScene（`systems/BaseScene.h`）

全シーンの基底クラス（抽象クラス）。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, Input*, SpriteCommon*)` | 純粋仮想。シーンの初期化 |
| `Finalize()` | 純粋仮想。シーンの終了処理 |
| `Update()` | 純粋仮想。毎フレームの更新 |
| `Draw()` | 純粋仮想。毎フレームの描画 |
| `SetSceneManager(SceneManager*)` | シーン遷移を依頼するための SceneManager を受け取る |
| `SetGameContext(GameContext*)` | シーンをまたいで残す値（GameContext）を受け取る |

- 派生クラスは `sceneManager_`（protected）を使って `ChangeScene()` を呼べる。シーンをまたいで残す値は `gameContext_`（protected）で読み書きする。

### GameContext（`systems/GameContext.h`）

シーンをまたいで残す値をまとめた構造体。SceneManager が 1 つだけ持ち、シーンを作り直すたびに `SetGameContext()` で渡す。

| 値 | 内容 |
| --- | --- |
| `stageProgress` | ステージの進み具合（StageProgress） |
| `stageResult` | クリア画面へ渡すプレイの結果（StageResult） |
| `continuePoint` | コンティニューで再開する位置（ContinuePoint） |

### AbstractSceneFactory（`systems/AbstractSceneFactory.h`）

シーン生成のインターフェース。`CreateScene(const std::string&)` を純粋仮想で持つ。

### SceneFactory（`systems/SceneFactory.h/.cpp`）

シーン名の文字列から実際のシーンを生成する。

| シーン名 | 生成されるクラス |
| --- | --- |
| `"GAME"` | GameScene |
| `"CLEAR"` | ClearScene |
| `"GAMEOVER"` | GameOverScene |
| 上記以外 | `nullptr` |

### SceneManager（`systems/SceneManager.h/.cpp`）

シングルトン。現在のシーンを 1 つだけ保持し、更新・描画・切り替えを行う。

| 関数 | 内容 |
| --- | --- |
| `GetInstance()` | インスタンスの取得 |
| `SetFactory(AbstractSceneFactory*)` | シーン生成に使う工場を登録する |
| `SetCommonPtr(Obj3dCommon*, Input*, SpriteCommon*)` | 各シーンに渡す共通リソースを登録する |
| `ChangeScene(const std::string&, SceneTransition::Style)` | 指定した演出（省略時は `Fade`）で暗転を始め、画面を覆い終わったら次のシーンを予約する。実際の切り替えはその直後の `Update()` の冒頭。最初のシーンだけは暗転せずに切り替える。暗転中に呼ばれたら無視する |
| `StartTransition(std::function<void()>)` | シーンを切り替えずに暗転だけを行い、画面を覆い終わった瞬間に渡された処理を1回呼ぶ（落下リスタート用） |
| `IsTransitioning()` | 暗転中なら true。GameScene はこれを見て入力・ゲームの進行を止める |
| `Update()` | 予約があれば「旧シーンの Finalize → 新シーンの生成 → SetSceneManager → SetGameContext → Initialize」を行ってから、現在のシーンを更新する |
| `Draw()` | 現在のシーンを描画する |
| `Finalize()` | 現在のシーンを終了・解放する |

- 切り替えのたびにシーンは破棄・再生成されるため、シーンをまたいで残す値は、SceneManager が持つ `GameContext` に入れる。
- `Update()` では暗転を進めてから、シーンの切り替え予約の処理とシーンの更新を行う。`Draw()` ではシーンの描画の後に暗転を重ねる。

### SceneTransition（`systems/SceneTransition.h/.cpp`、`systems/transition/`）

画面のつながりが切れる瞬間（シーンの切り替え・落下リスタート）を隠す暗転。シーンを切り替えても途中で消えないよう SceneManager が持つ。
タイトル → プレイはカメラワークでつながっているため使わない。

| ファイル | 内容 |
| --- | --- |
| `systems/SceneTransition.h/.cpp` | 暗転の進め方（段階・覆い具合・覆い終わったときの処理の呼び出し）と、画面全体を覆う黒のスプライト。演出のクラスを種類ごとに 1 つずつ生成して持ち（コンストラクタ）、今の演出の `Update()` / `Draw()` を呼ぶ。`Style` の範囲外の番号は `Fade` として扱う（`GetCurrentEffect()`） |
| `systems/transition/ITransitionEffect.h` | 演出 1 種類分の見た目の基底クラス。`Initialize(spriteCommon, fadeSprite)` / `Finalize()` / `GetCoverDuration()` / `GetRevealDuration()` / `Update(coverRate, isRevealing)` / `Draw()` |
| `systems/transition/TransitionEffectUtil.h` | 演出どうしで共有するもの（画像のパス・色・画面の大きさ・中心基準のスプライトの生成 `CreateBandSprite()`・スプライトを置く `PlaceSprite()`・進み具合の計算 `GetStaggeredProgress()` / `GetRangeProgress()` など） |
| `systems/transition/○○Transition.h/.cpp` | 演出ごとのクラス（`FadeTransition` / `RailStripesTransition` / `FallAndLiftTransition` / `RetryCutInTransition` / `InkBurstTransition` / `InkDripTransition` / `RailPaintTransition` / `GoalStampTransition` / `CloudRiseTransition`）。その演出のスプライト・調整用の定数・スプライトの置き方・重ねる順番を持つ |

| 段階 | 内容 |
| --- | --- |
| `None` | 何もしていない |
| `Covering` | 演出ごとの時間をかけて画面を覆う |
| `Covered` | 覆いきった画面を1フレーム描画した後、`Start()` で渡された処理を1回呼ぶ |
| `Revealing` | 演出ごとの時間をかけて画面を戻す |

| 演出（`Style`） | 使う場面 | 覆う / 戻す時間 | 内容 |
| --- | --- | --- | --- |
| `Fade` | 上記以外のシーンの切り替え | 0.4 / 0.4 秒 | 黒の濃さを `Easing::EaseInOutCubic` で変える |
| `RailStripes` / `FallAndLift` / `RetryCutIn` | 落下リスタート（ImGui の「Fall Transition」で選ぶ） | — | 落下リスタート用の案 |
| `InkBurst` | ゲーム → クリア（初期値） | 0.9 / 0.7 秒 | 自分の黄色いインクのしみ 13 個が、画面の中心から外へ順に弾けて広がり（`EaseOutBack`）、最後に隙間を黄色で塗って覆う。戻すときは塗りを消し、しみが少し持ち上がってから下へ垂れ落ちる（`EaseInBack`） |
| `InkDrip` | ゲーム → ゲームオーバー | 1.1 / 0.7 秒 | 画面を少し暗くしながら、上の縁を暗いインクで埋め、太さの違う 16 本のインクが順番ばらばらに加速しながら垂れてきて覆う。垂れた先にはピンクの縁取りが見える。戻すときは、覆ったインクがひとかたまりのまま下へ沈んでいく |

| `RailPaint` | ゲーム → クリア（案） | 0.9 / 0.6 秒 | 斜めのピンクのレールの線 8 本が左端から右端まで走り、そのあとを黄色いインクが両端の丸い帯になって塗り進んで覆う。戻すときは塗った帯が右へ抜けていく |
| `GoalStamp` | ゲーム → クリア（案） | 1.4 / 0.6 秒 | 画面を少し暗くし、「GOAL!」の文字を 3 倍の大きさから押しつけて左右に揺らす。押した衝撃で周りにしみが 5 つ飛び、中央から黄色いインクが広がって覆う。戻すときは、広がったインクが縮みながら下へ落ちる |
| `CloudRise` | ゲーム → クリア（案） | 1.0 / 0.7 秒 | 7 段 × 9 個の雲のかたまり（白と薄い水色の円）が、下の段から順にふくらみながら湧き上がって画面を包む。戻すときは画面の中央から左右に割れる |

- 演出の画像（インクのしみ・白い円・「GOAL!」）は `tools/generate_transition_assets.py` で生成する（`resource/UI/transition/`）。しみの位置・大きさ・傾きは `InkBurstTransition.cpp` の `kInkSplatLayouts` / `GoalStampTransition.cpp` の `kStampSplashLayouts` で決めている。
- クリアへ切り替える演出は、Edit モードの「GameScene Debug」パネルの「Clear Transition」で選び、「Preview Clear Transition」でその場で見た目を確認できる（落下リスタートの「Fall Transition」と同じ使い方）。ボスを倒してクリア画面へ移るときに使う。
- 進め方（SceneTransition）と見た目（`ITransitionEffect` を継承した演出ごとのクラス）を分けているため、後から見た目だけを別の演出に差し替えられる。
- 画面全体を覆うスプライトは SceneTransition が 1 枚だけ持ち、各演出の `Initialize()` に渡す（`Fade` は黒の濃さを変え、`RetryCutIn` / `InkBurst` / `InkDrip` / `GoalStamp` / `CloudRise` は色を掛けて画面を暗くする・隙間を塗るのに使う）。
- 演出を足すときは、`ITransitionEffect` を継承したクラスを `systems/transition/` に作り、`SceneTransition::Style` と SceneTransition のコンストラクタの一覧に足す（`Style` の最後の種類が変わったら `kStyleCount` も直す）。

---

## 3. scenes（シーン）

### GameScene（`scenes/GameScene.h`、`scenes/GameScene*.cpp`）

本編。レールに沿ってカメラとプレイヤーが進み、的と敵を撃つ。
プレイヤー・カメラ・弾・的・敵などの処理はそれぞれのクラスに任せ、GameScene は「呼び出す順番」「Edit / Play モードの切り替え」「開始演出とのつなぎ」「勝敗判定」「デバッグ表示」を担当する。

| ファイル | 内容 |
| --- | --- |
| `GameScene.cpp` | シーンの骨組み。`Initialize()` / `Finalize()` / `Update()`（更新の入口）/ `UpdateCursorVisibility()` / `UpdateSceneDistanceFade()` / `Draw()` |
| `GameSceneGameplay.cpp` | プレイ中の毎フレームのゲーム処理。`UpdateGameplay()` と、そこから順番に呼ぶ各段階の関数（`UpdatePlayModeChange()` / `UpdateStartSequence()` / `UpdateRailRiding()` / `UpdatePlayCamera()` / `UpdateCutscenes()` / `UpdateEnemies()` / `UpdatePlayerMovement()` / `UpdateShooting()` / `UpdateTargets()` / `UpdateGoalAndMidBoss()` / `UpdateBoss()` / `UpdateHud()` など）、`UpdateRailSwitchSlow()` |
| `GameSceneFlow.cpp` | ゲームの流れ。始め直し（`ResetPlayState()` / `StartPlaySequence()` / `StartFromContinuePoint()` / `BoardAtPlayStartPoint()`）・チェックポイント（`UpdateCheckpoint()` / `RespawnAtCheckpoint()`）・ミスと残機（`RestartAfterMiss()` / `LoseLife()` / `StartDefeat()` / `UpdateDefeat()`）・鍵のレールとステージの切り替え（`ApplyRailLocks()` / `SwitchStage()` / `ResetOtherStageRailLocks()`）・出発と帰還（`MakeDepartureContext()` / `PlayBoardedEffects()` / `RestartFromReturnJump()` / `PlayReturnLandEffects()` / `PlayBarrierBreakEffects()`）・クリア（`StartStageClear()` / `UpdateStageClear()` / `WriteStageResult()`）・ボス戦（`StartBossDefeat()` / `UpdateBossDefeat()` / `StartBossPhaseChange()` / `UpdateBossRingAttack()`） |
| `GameSceneDebugUI.cpp` | ImGui のデバッグ用の画面。`ShowStatusWindow()` / `ShowEditorPanels()` / `ShowEditorSelector()` / `ShowDebugPanelContents()` |
| `GameSceneInternal.h` | 上の 4 つのファイルで共通して使う定数（調整項目のグループ名・項目名など）と、調整項目から演出の種類を取得する関数（`GameSceneInternal` 名前空間） |

#### 持っているもの

| メンバ | 内容 |
| --- | --- |
| `skybox_` | 背景のスカイボックス |
| `railEditor_` | レールのデータと編集ツール（RailEditor） |
| `ground_` | 簡易的な地面（Ground） |
| `startPlatform_` | 最初のレールの手前に置くスタート台と出発ゲート（StartPlatform） |
| `sun_` | 平行光源を太陽の高さ・方角から設定する（Sun） |
| `player_` | プレイヤー（Player） |
| `railCamera_` | レール追従カメラ（RailCamera） |
| `debugTopCamera_` | 俯瞰デバッグカメラ（DebugTopCamera） |
| `bulletManager_` | プレイヤーの弾（PlayerBulletManager） |
| `homingShotManager_` | サブウェポン（Q）の弾（HomingShotManager） |
| `inkTank_` | メインの弾とサブウェポンで使うインクタンク（InkTank） |
| `targetManager_` | 的（TargetManager） |
| `goalTarget_` | ゴールの的（GoalTarget）。ゴールのレールに乗ると現れて先を並走し、壊すとステージクリア |
| `boss_` | 最後のステージのボス（Boss）。輪の中心に浮かび、倒すとクリア画面へ移る |
| `midBoss_` | ステージ3の中ボス（MidBoss）。ゴールのレールに乗ると、ゴールの的の代わりに現れて先を飛びながら撃ってくる。倒すとステージクリア |
| `bossHpGauge_` | ボスの体力ゲージ（BossHpGauge） |
| `bossPhaseBannerUI_` / `bossRingHintUI_` | ボスが2形態目に変わったときの「まだ終わらない!!」/ 輪を塗り返す予告のときの「W / S + SPACE で となりの輪へ!」（どちらも StageClearUI を画像と高さを変えて使う） |
| `enemyManager_` | 雑魚敵（EnemyManager） |
| `startSequence_` | ステージ開始演出（StartSequence）。タイトルロゴもこの中で表示する |
| `reticle_` | 画面中央のレティクル（Reticle） |
| `inkGauge_` | レティクルの右横のインクの残りのゲージ（InkGauge） |
| `inkEffect_` | インクのしぶき・的の破片・閃光の演出（InkEffectManager） |
| `comboCounter_` | 連鎖数（ComboCounter） |
| `stageHUD_` | 残機・壊した的の数・連鎖数の表示（StageHUD） |
| `stageClearUI_` | 「STAGE CLEAR!」の表示（StageClearUI） |
| `damageInkEffect_` | 体力を画面の縁から迫る敵のインクで表現する（DamageInkEffect） |
| `speedLines_` | スピード線（SpeedLines） |
| `helpOverlay_` | H キーで開く操作説明（HelpOverlay） |
| `screenImpact_` | ヒットストップと画面の揺れ（ScreenImpact） |
| `departureDirector_` | 出発の演出の切り替えと進行（DepartureDirector） |
| `returnJump_` | ゴールの的を壊したあと、大ジャンプでスタート台へ戻る演出（ReturnJump） |

#### 初期化（Initialize）

1. カメラ `"default"`（プレイ用）を作る。
2. スカイボックス、RailEditor、Ground を生成する。地面の格子はレールの開始地点を基準にそろえ、タイルは毎フレームの更新でカメラの真下を中心に並べる。
3. GlobalVariables にグループ `GameScene` を作る。調整項目は各クラスが自分の Initialize で登録する。
4. Player、RailCamera、DebugTopCamera（カメラ `"debug_top"` を作る）、PlayerBulletManager を生成する。
5. TargetManager / GoalTarget / EnemyManager を生成する。
6. Reticle、StageHUD、StageClearUI、撃破演出用パーティクルのグループ、StartSequence を生成する。StartSequence には出発ゲートを開け閉めするためにスタート台を渡す。
7. DepartureDirector と ReturnJump を生成する。弾・しぶきが台に着いたらインクを塗るよう、PlayerBulletManager と InkEffectManager に着地の処理（`SetLandingHandler()`）を渡す。

#### 毎フレームの更新（Update）の流れ

1. スカイボックス・パーティクル・地面・スタート台の出発ゲート・レティクル・各エディターを更新する。的・敵のエディターの編集結果は、TargetManager / EnemyManager の `UpdateEditor()` で的・敵のリストに反映する。
   - ScreenImpact を進め、ヒットストップ中はスタート台とインクの演出の時間を止める。
   - 遮断棒が跳ね上がった瞬間（`StartPlatform::IsBarBurstTriggered()`）に、ゲートからインクを飛び散らせ、ヒットストップ・画面の揺れ・放射ブラーをかける。出発台を使う演出なら、この瞬間に `DepartureDirector::Prepare()` で使う演出を決める。
2. `UpdateGameplay()` で次の処理を順番に行う。
   1. Play に入った瞬間は、Rail Editor で編集中のレールと選択中の制御点を覚えてから、`ResetPlayState()` と `StartPlaySequence()`（`startSequence_->Start()`）を呼ぶ。ImGui の「Skip Title」が ON なら、続けて `Player::BoardRailStart()` でレールの始点に乗せ、タイトル・スタート台を飛ばしてすぐプレイを始める。「Start From Selected Point」が ON で制御点を選んでいれば、同じくタイトル・スタート台を飛ばし、その制御点の位置（`RailEditor::GetTOfControlPoint()`）から始める（落下リスタートと R キーのやり直しも同じ位置から）。Edit に戻った瞬間は `startSequence_->Stop()` を呼び、出発の演出・大ジャンプ・ゴールの的を止めて、覚えておいたレールと制御点を選び直す（`RailEditor::SelectPoint()`）。
   2. Play 中は `startSequence_->Update()` にプレイヤーの座標を渡して呼び、`isGameplayActive`（Play 中かつ開始演出が終わってプレイ可能。大ジャンプの最中は false）と `isPlayerMovable`（開始演出のうちスタート台の上を動ける段階）を求める。ゲートを開け始めた瞬間に始める出発の演出（CountdownFlip）は、ここで `Prepare()` と `Begin()` を呼んで始める。
   3. マウスカーソルの表示を切り替える（`UpdateCursorVisibility()`）。
   4. `Player::UpdateRailProgress()` でレールを進め、`Player::UpdateBasePose()` で基準位置・基準向きを求める。
   5. `RailCamera::Update()` でカメラをプレイヤーの後ろ上に置き、照準の入力を反映する（スタート台の上を動ける間も照準を動かせる）。地面の高さとスタート台を渡し、カメラがめり込まないようにする。
   6. 状態確認用のデバッグウィンドウ（`ShowStatusWindow()`）。
   7. `Player::UpdateTransform()` でプレイヤーをレールの上に立たせ、照準の方向へ向ける。出発の演出中は `DepartureDirector::Update()`、大ジャンプの最中は `ReturnJump::Update()` でプレイヤーの表示を上書きする。大ジャンプで跳び上がった瞬間（`ConsumeLaunched()`）にプレイヤーをスタート台の上へ移して照準を戻し、「STAGE CLEAR!」を出す。着地した瞬間（`ConsumeLanded()`）に今のステージをクリアしたことにし（`StageProgress::clearedStages`）、最後のステージなら `StartStageClear()`、それ以外は `RestartFromReturnJump()` を呼ぶ。出発ゲートを開け始めた瞬間（`StartSequence::IsGateOpenTriggered()`）に、開けたゲートのステージへ `SwitchStage()` で切り替える。カメラは「タイトル・回り込み（StartSequence）→ 出発の演出 → 大ジャンプ → ゲートを映すカメラ」の優先順で上書きし、最後に画面の揺れを足す。
   8. 敵の更新、敵弾とプレイヤーの当たり判定、ゲームオーバー判定。
   9. `Player::UpdateMovement()` でジャンプ・WASD 移動・着地判定を行う。地面まで落ちたら、プレイ中なら `LoseLife()`、出発前のスタート台の上なら `RestartAfterMiss()` を呼ぶ。`isPlayerMovable` の間も同じく動かす。出発台を使う演出なら、出発台の手前の線を越えたら演出を始める。歩いてレールへ乗ったとき・出発の演出がレールへ乗せ終えたときは `StartSequence::NotifyBoarded()` を呼び、`PlayBoardedEffects()` で足元から輪・インクのしぶき・インクの跡を出す。
   10. 射撃（手元からインクのしぶきも出す。プレイ中はインクを使う。スタート台の上では的・敵に当たらない試し撃ち）、サブウェポン（Q）の発射、インクタンクの戻り、弾の移動、的・敵と弾の当たり判定、サブウェポンの弾の着弾、壊れた的ごとの演出と連鎖数の加算、ゴールの的の並走と当たり判定・クリア判定、弾の行列の更新、レティクルの色の更新。
   11. 演出・スピード線・HUD・「STAGE CLEAR!」の更新。レールを進んでいる間は、通った区間を塗り、足元から後ろへしぶきを飛ばし、スピード線を出す。
3. デバッグ用のキー操作（F4 / F5）と、Edit モード中の ImGui パネル（`ShowEditorPanels()`）を処理する。

- 4〜10 のうち入力・移動・当たり判定・勝敗判定は、`isGameplayActive` が true のときだけ動く。Edit 中・開始演出中は表示の更新だけ行う。

#### ゲームの仕様

| 項目 | 内容 |
| --- | --- |
| 射撃 | 左クリックを押している間、0.1 秒ごとに連射する（押した瞬間に 1 発目を撃つ）。プレイヤーの手元（`Player::GetMuzzlePosition()`）から弾を発射する。的をレティクルで狙えている（レティクルの中心が赤い）とき、またはレティクルの方向が敵・ゴールの的の当たり判定の球を通るときは、レティクルの線（カメラの前方へ伸ばした線）の上の、一番手前のものと同じ奥行きの点へ向けて撃つ（中心そのものは狙わず、弾はいつもレティクルの通りに飛ぶ。手元から前方へ 1.0 より手前にあるものは狙わない）。どちらも無いときは、カメラの前方 12.0 の点（レティクルの先。手元からはおよそ 9 先で、射程 10 より手前）へ向けて撃つ |
| インク | プレイ中（`isGameplayActive` の間）は、メインの弾1発ごとに `inkMainShotCost` のインクを使う。足りないときは撃たず、インクのゲージを赤く点滅させる（InkTank・InkGauge を参照） |
| サブウェポン | プレイ中に Q を押すと、`inkHomingShotCost` のインクを使って、画面に映っている近くの的へ3発の弾を飛ばす（HomingShotManager を参照）。インクが足りないときはゲージを赤く点滅させ、狙える的が無いときは撃たずにインクも使わない。飛んでいる弾は `ResetPlayState()`・`SwitchStage()`・大ジャンプの始まり・Edit へ戻るときに消す |
| 試し撃ち | スタート台の上（`isPlayerMovable` の間）でも撃てる。この弾は的・敵に当たらず、台に着いたところにインクを塗る。インクは使わない（サブウェポンは撃てない） |
| 出発の演出 | ImGui の「Departure」で選んだ演出で、スタート台からレールへ移る（Title の Departure を参照） |
| 落下リスタート | どのレールにも乗れずに地面の高さまで落ちたら暗転（`SceneManager::StartTransition()`）を始め、画面を覆っている間に `ResetPlayState()` を呼ぶ（`RestartAfterMiss()`）。開始演出は挟まない。チェックポイントを通っていれば、続けて `RespawnAtCheckpoint()` でそこから始め直す。プレイ中に落ちたときは残機を 1 つ減らす（出発前にスタート台から落ちたときは減らさない） |
| 残機 | 最大 3（`kMaxLives`）。落下・体力 0 で 1 つ減り（`LoseLife()`）、残っていれば落下リスタートと同じ暗転でやり直す（体力は満タンに戻る）。0 になったら、そのときのボスの形態を `ContinuePoint::bossPhase` に書き込み、やられ演出のあと GAMEOVER へ移る。`ResetPlayState()` では戻さず、Play に入ったとき（コンティニューを含む）と R キーのやり直しで満タンに戻す |
| チェックポイント | レールを進んでいる間に、チェックポイントにした制御点（`isCheckpoint`）を通ったら、レールと制御点・その時点の的ごとの生存状態を覚える（`UpdateCheckpoint()`）。落ちたらその制御点の位置からレールに乗せ、的を覚えた状態に戻す（チェックポイントより前に壊した的は壊れたまま、後の的は復活する）。体力・敵・今の連鎖数・レールの塗りは最初の状態に戻り、最大連鎖数はそれまでの記録を残す（チェックポイントを通っていなければ 0 に戻る）。Play に入り直したときと R キーのやり直しでは忘れる。「Start From Selected Point」で始めたときは、始めた制御点より手前のチェックポイントは通ったものとしない |
| ステージ選択 | スタート台の真ん中から始まり、行きたいステージのゲートの前の目印で SPACE を押すと、そのゲートが開き、`SwitchStage()` でそのステージのレール・的・敵に切り替わる（ゲートの番号とステージの番号は同じ）。最後のステージのゲートは、ステージ1〜3をすべてクリアするまで開けられない。クリアしたステージは `StageProgress::clearedStages` に残り、Play に入ったとき（コンティニューを除く）と R キーのやり直しで忘れる |
| ゴールの的 | ゴールのレール（Rail Editor の「Goal Rail」を ON にしたレール。ステージ1は Rail 5）に乗ると、ゴールの的（GoalTarget）が現れてプレイヤーの先を並走する。ゴールのレールは終点でレールから外れず止まるため、壊すまで撃ち続けられる（ほかのレールの終点ではレールから外れて落ちる） |
| 中ボス | ステージ3（`StageInfo::kMidBossStageIndex`）では、ゴールのレールに乗ってもゴールの的を出さず、代わりに中ボス（MidBoss）が現れて先を飛びながら撃ってくる。現れた瞬間に「撃ちまくれ!!!」を出し、体力はボスの体力ゲージ（1形態目の色）に出す。中ボスの弾のダメージ・攻撃の速さには、雑魚敵と同じく敵に付いた枠の力が効き、敵に力が付いた瞬間は中ボスにも力が吸い込まれる演出を出して、敵の側のカットインを出す。倒したらゴールの的を壊したときと同じ流れ（大きな破片・ヒットストップ・大ジャンプ）でクリアにする。落ちてやり直したときは体力満タンの出ていない状態に戻す |
| ボス戦 | 最後のステージ（ステージ4）では、ゲートからのレールの終点で輪（ループするレール）へ自動で飛び移り、輪の中心のボス（Boss）の周りを回りながら撃つ。輪に乗った瞬間に照準がボスへ向く（`RailCamera::TurnAimToward()`）。輪に乗っている間だけボスが攻撃する。輪に乗っている間は、ゲートからのレールを出ていない状態（点線）にする。ボスを倒すと、体が震えて小さな破片を出し続け、1.2 秒後に大きく弾けて消えて「STAGE CLEAR!」を出し、倒してから 3.4 秒後に結果を書き込んでクリア画面へ移る。残機を減らしてやり直すときはボスの体力を残し（弾は消す）、Play に入り直したとき・R キー・Edit へ戻ったときに1形態目の満タンへ戻す |
| プレイヤーの体力 | 最大 100 の連続した値。雑魚敵の弾は `enemyBulletDamage`、ボスの弾は種類ごとのダメージを受ける（同時に複数当たっても一番大きい 1 回分だけ）。最後にダメージを受けてから `hpRegenStartDelay` 秒たつと、1 秒あたり `hpRegenSpeed` ずつ戻る（プレイ可能な間だけ進む）。0 で残機が 1 つ減る。体力が減った瞬間は、画面を小さく揺らす（幅 0.1・0.25 秒、ヒットストップなし。`ScreenImpact::TriggerIfStronger()`。無敵中で減らなかったときは揺らさない） |
| 当たった手応え | 弾（サブウェポンの弾も）が何かに当たったフレームは、レティクルにヒットマーカーを出す（`Reticle::NotifyHit()`。的を壊した・雑魚敵を倒した・ゴールの的を壊した・中ボスやボスを倒したときは赤い倒したときのマーカー）。雑魚敵を倒した瞬間は、0.05 秒のヒットストップと小さな揺れ（幅 0.08・0.2 秒）を入れる（`TriggerIfStronger()` なので、続いている大きな揺れは打ち消さない） |
| 鍵の的の光の筋 | 鍵の的を壊してレールが出たフレームに、壊れた的から、出たレールの管が伸び始める位置（`RailEditor::GetGrowingTubeTip()`）へ光の粒の筋を飛ばす（`InkEffectManager::EmitRailUnlockStreak()`）。同じレールの鍵の的がまだ残っていてレールが出ないときは飛ばさない |
| クリア | ゴールの的の体力を 0 にして壊したら（ステージ3は中ボスを倒したら）ステージクリア。普通の的より派手な破片（`InkEffectManager::EmitGoalBreak()`）を出し、0.2 秒のヒットストップ・画面の揺れ・的を中心にした放射ブラーをかける。そのまま `ReturnJump` を始め、1.2 秒待つ間は破片・しぶきを 0.3 倍のスローにする。跳び上がった瞬間に「STAGE CLEAR!」を出す。スタート台に着地したら、ステージ1〜3なら `RestartFromReturnJump()` でスタート台の上から始め直し（次のステージのゲートを選べる）、最後のステージはゴールの的を置かず、ボスを倒すとクリア画面へ移る（的を全部壊すことはクリアの条件にしない）。プレイ会用の設定でも流れは同じで、ステージ1をクリアすると大ジャンプでスタート台へ戻り、クリア画面へは移らない |
| 復活の見せ方 | 落下リスタート・残機を減らしたやり直し・コンティニューで始めるときは、透明な体がだんだん元に戻る見せ方にする（`Player::StartReveal()`、0.8 秒）。暗転が明けてから進める。見せ方は Edit モードの「GameScene Debug」パネルの「Respawn Reveal」で、Stripes（細い横じまだけ見えている状態から、しまが太くなってすき間が埋まる）と Sweep（光る境界線が下から上へ通り、線より下だけ見える）から選ぶ。「Preview Respawn Reveal」でその場で確認できる。選んだものは調整項目 `respawnRevealStyle` に入り、Global Variables の Save で保存する（初期値は Stripes） |
| やられ演出 | 残機が 0 になったら、すぐには切り替えず `StartDefeat()` を呼ぶ。自機が敵のインク（ピンク）になって弾け（`InkEffectManager::EmitDefeatBurst()`）、一瞬動きを止めて（0.15 秒）画面を揺らし、自機を中心に放射ブラーをかける。自機は描かず、操作・判定は止め、敵とインクの演出は 0.35 倍のスローで動かす。カメラはその場に止まる |
| ゲームオーバー | やられ演出が始まってから 1.4 秒たったら（`UpdateDefeat()`）、暗いインクが垂れる演出（`InkDrip`）で GAMEOVER へ移る |
| 当たり判定 | すべてモデルの頂点から求めた境界球（`Model::BoundingSphere`）同士の重なりで判定する。プレイヤーはワールド行列で変換した球（`Obj3D::GetWorldBoundingSphere()`）、雑魚敵は今の位置・向きと表示スケール 0.4 から求めた球（予備動作・当たったときの変形は含めない）、弾・的は現在座標と表示スケール（的は狙えている・いないの大きさ）から求めた球を使う |

- レール移動・ジャンプ・体力などプレイヤーの仕様は Player、カメラと照準の仕様は RailCamera、弾の仕様は PlayerBulletManager、的の仕様は TargetManager を参照。

#### 主な関数

| 関数 | 内容 |
| --- | --- |
| `ResetPlayState()` | Player・RailCamera・TargetManager・GoalTarget・MidBoss・EnemyManager を初期状態に戻し、弾を消し、アクティブレールを 0 番にする。演出・画面の揺れ・出発の演出・大ジャンプ・「STAGE CLEAR!」も止める |
| `UpdateCheckpoint()` / `RespawnAtCheckpoint()` | 通ったチェックポイントを覚える / 覚えたチェックポイントからレールに乗せ、的の生存状態を戻す |
| `ApplyRailLocks(isInstant)` | 鍵の的が残っているレールを TargetManager から求め、RailEditor に渡す。最後のステージでは、2形態目で現れる輪（`Boss::GetPhase2RailIndex()`）を2形態目に変わるまで出さず、輪に乗っている間はループしないレール（ゲートからのレール）を出ていない状態にする。毎フレームは的の判定の後に演出つきで、`ResetPlayState()` と `RespawnAtCheckpoint()` ではすぐに反映する。出ているかは的の状態から毎回求めるため、チェックポイントで的を戻すとレールも戻る |
| `MakeDepartureContext()` | 出発の演出が動かす・参照するもの（DepartureContext）をまとめる |
| `PlayBoardedEffects(position)` | レールに乗って「GO!」を出す瞬間の演出（輪・しぶき・インクの跡）。大ジャンプでスタート台に着地したときにも使う |
| `SwitchStage(stageIndex)` | 編集・プレイするステージを切り替える。`StageProgress::currentStageIndex` に書き込み、レール・的・敵のエディターを同じステージに切り替え、通ったチェックポイントを忘れ、レールの出方を戻す。Edit 中は Rail Editor の Stage の一覧、Play 中は出発ゲートを開け始めた瞬間に呼ぶ |
| `StartBossDefeat()` / `UpdateBossDefeat()` | ボスを倒した瞬間に、最後のステージをクリアしたことにしてクリア画面へ移るのを待ち始める / 体が消えるまで、体を震わせて小さな破片を出し続け、`kBossDefeatVanishTime` で大きく弾けさせて「STAGE CLEAR!」を出す |
| `StartBossPhaseChange()` | ボスが2形態目に変わり始めた瞬間の演出（破片・ヒットストップ・揺れ・放射ブラー・1 秒のスロー・「まだ終わらない!!」）。内側の輪は `ApplyRailLocks()` がボスの形態を見て出す |
| `UpdateBossRingAttack(isOnBossLoop, deltaTime)` | ボスの輪を塗り返す攻撃を、輪の色（`RailEditor::SetRailTint()`）・塗られた輪に乗っている間のダメージ（`Player::TakeContinuousDamage()`）・飛び移り方の案内に反映する。案内は、今回のプレイで輪から輪へ飛び移ったことが無い間だけ、予告が始まるたびに出す |
| `RestartFromReturnJump(landedPos)` | 最後のステージ以外で、大ジャンプでスタート台に着地したときに、チェックポイントを忘れ、残機を満タンにし、`ResetPlayState()` で全部を戻してから `StartSequence::StartFromStandby()` でスタート台の上を動ける段階から始める。最後に着地の演出（輪・しぶき・インクの跡・ヒットストップ・揺れ・放射ブラー）を出す |
| `UpdateGameplay()` | レール進行・カメラ・プレイヤー・敵・弾・的・勝敗判定の各段階の関数を、決まった順番で呼び出す。段階の間で受け渡す値は、1フレームの間だけの `GameplayFrame` に入れる |
| `UpdateCursorVisibility(isPlayMode)` | Edit 中はカーソルを常に表示し、Play 中は TAB で表示を切り替える |
| `ShowStatusWindow()` | 「Rail Branch Debug」ウィンドウを表示する（ImGui がある構成のみ） |
| `ShowEditorPanels()` | 「Editors」（`ShowEditorSelector()`）と、選ばれていれば「GameScene Debug」（`ShowDebugPanelContents()`）・「PostProcess Settings」を表示する（ImGui がある構成のみ） |

#### GlobalVariables の調整項目（グループ `GameScene`）

`resource/GlobalVariables/GameScene.json` に保存され、実行中の ImGui 編集と外部ファイルの書き換えが反映される。
グループは GameScene が作り、各項目は担当するクラスが登録・取得する。

| キー | 初期値 | 登録するクラス | 内容 |
| --- | --- | --- | --- |
| `railSpeed` | 6.0 | Player | レール全体の進行速度 |
| `playerMaxHp` | 100 | Player | プレイヤーの体力の最大値（次にやり直したときから反映される） |
| `hpRegenStartDelay` / `hpRegenSpeed` | 3.0 / 12.0 | Player | 最後にダメージを受けてから体力が戻り始めるまでの秒数 / 1 秒あたりに戻る体力 |
| `enemyBulletDamage` | 30 | GameScene | 雑魚敵の弾が当たったときに減る体力 |
| `inkCapacity` | 100 | InkTank | インクタンクの容量 |
| `inkMainShotCost` / `inkHomingShotCost` | 2 / 35 | InkTank | メインの弾1発 / サブウェポン1回で使うインク |
| `inkRegenDelay` / `inkRegenSpeed` | 0.5 / 50 | InkTank | 最後にインクを使ってから（左クリックを押している間も含む）戻り始めるまでの秒数 / 1 秒あたりに戻るインク |
| `homingShotRange` | 25 | HomingShotManager | サブウェポンで狙う的を探す、プレイヤーからの距離 |
| `homingShotFlightTime` | 0.6 | HomingShotManager | サブウェポンの弾が撃ってから的に着くまでの秒数 |
| `homingShotGoalDamage` | 1 | HomingShotManager | サブウェポンの弾がゴールの的に1発当たったときに減らす体力（メインの弾1発と同じ） |
| `cameraHeightOffset` | 0.8 | RailCamera | カメラの回転の中心をレールより上に置く量 |
| `cameraDistance` | 3.0 | RailCamera | カメラをプレイヤーの後ろへ離す距離 |
| `cameraFollowSharpness` | 8.0 | RailCamera | レールの向きへカメラが追従する速さ（大きいほど遅れが小さい） |
| `mouseSensitivity` | 0.0004 | RailCamera | マウス照準の感度 |
| `aimPitchLimit` | 0.5 | RailCamera | 照準の上下の可動範囲（ラジアン。左右は制限しない） |
| `aimHitAngle` | 0.09 | TargetManager | レティクルが的を捉えたとみなす角度（ラジアン） |
| `goalTargetMaxHp` | 12 | GoalTarget | ゴールの的の体力（次にやり直したときから反映される） |
| `goalTargetAheadDistance` | 10.0 | GoalTarget | ゴールの的がプレイヤーより先を並走する距離（レールに沿った距離） |
| `goalTargetHeight` | 1.5 | GoalTarget | ゴールの的のレールからの高さ |
| `fogDensity` | 1.0 | Ground | 雲の上に重ねる霧の濃さの倍率 |
| `sunElevationDegree` / `sunAzimuthDegree` | 25 / 50 | Sun | 太陽の高さ・方角（度。方角はレール開始地点の進行方向から右回り） |
| `sunIntensity` / `sunColor` | 1.5 / (1, 0.92, 0.8) | Sun | 光の明るさ・色 |
| `sunShadowBrightness` | 0.2 | Sun | 光が当たらない面の明るさの下限（光が真正面から当たる面を 1 としたときの割合。0 で今までどおり真っ暗）。シェーダー（`Object3d.PS.hlsl`）で、平行光源の当たり具合がこの値より暗い面だけを、この値まで持ち上げる（日が当たっている面は変えない） |
| `fallTransitionStyle` / `clearTransitionStyle` | RailStripes / InkBurst | GameScene | 落下リスタート・クリアへの切り替えの演出（ImGui で選ぶ。クリアの方はボスを倒したときに使う） |
| `departureStyle` | CountdownFlip | GameScene | 出発の演出（ImGui の「Departure」で選ぶ。DepartureStyle の番号） |

#### ImGui 表示

| ウィンドウ | 表示するモード | 内容 |
| --- | --- | --- |
| Rail Branch Debug | 常時 | FPS と 1 フレームの時間、レールの本数、アクティブレール、進行度、オンレール状態、敵の体力（EnemyManager が表示）、ボスの形態・体力・弾の数（最後のステージだけ）、プレイヤーの体力・残機など |
| Editors | Edit のみ | 下段の左半分。右の列に出すエディター（GameScene Debug / Target Editor / Enemy Editor / PostProcess Settings）を選ぶ。Ctrl+1〜4 でも切り替えられ、Scene ビューで的・敵をクリックするとそのエディターに切り替わる。保存していない変更があるエディターは名前の後ろに * を付ける。レール・的・敵の編集の Undo / Redo / Save All と、未保存のエディター名（Unsaved:）もここに出す。選んだエディターは imgui.ini に書き出し、次に起動したときも同じものを開く |
| GameScene Debug | Edit のみ（Editors で選んだとき） | タイトルを飛ばす設定、選んだ制御点から始める設定（Start From Selected Point）、落下リスタート・クリアへの切り替えの演出の選択と Preview、復活の見せ方（Respawn Reveal）の選択と Preview、出発の演出の選択（Departure。次にゲートを開けたときから使われる）、カメラ座標・回転の編集、ライティング |

- Edit モードの画面は、左の列に Rail Editor（縦いっぱい）、右の列に Editors で選んだエディター（縦いっぱい）、中央に Scene ビュー、下段の左半分に Editors、右半分に Global Variables を並べる（`EditorWidgets::ComputeLayout()`）。
- ImGui の英数字は標準フォント、日本語は `resource/fonts/NotoSansJP-Regular.ttf`（Noto Sans JP、SIL Open Font License。ライセンスは `NotoSansJP-OFL.txt`）で描く（`ImGuiManager::Initialize()` で標準フォントに日本語フォントを重ねて読み込む）。

### ClearScene（`scenes/ClearScene.h/.cpp`）

最後のステージのボスを倒したときに移る画面（プレイ会用の設定でも同じ）。

- 結果の表示は `ClearResultUI` に任せる（ImGui を使わないため Release 構成でも表示される）。`StageResult` の全ステージの合計を渡す。
- ランクは `ClearResultUI::CalculateRank()` で結果から決める（プレイ会用の設定でも同じ。2026-11-24 にランダムに決めるのをやめた）。
- クリア画面へ切り替える演出が画面を覆っている間は、結果を出し始めない。
- SPACE で、結果を出している途中なら飛ばしてすべて出し、出し終えて 0.5 秒たっていれば決定音（`decide.mp3`）を鳴らして GAME へ戻る（タイトルから始まる）。
- 効果音は `ClearResultUI` が鳴らす。「GAME CLEAR!」のジングル・しみが広がる音（3回）・数字が増えるたびのチッ・数え終わりのジャン・ランクのハンコ。どれも仮の音（`tools/generate_clear_se.py` で作る `resource/music/se/clear_*.wav`）で、音量は調整項目 `seVolume`。途中を飛ばしたときは、間の音はまとめて鳴らさず、まだならハンコの音だけ鳴らす。

### GameOverScene（`scenes/GameOverScene.h/.cpp`）

残機が 0 になったときの画面。ClearScene と同じ構成に、項目の選択を足したもの。

- 背景に `resource/circle.png` を赤系の色で表示する。
- 画面の中央より上に「GAME OVER」と「W/S でえらんで SPACE で決定」を描いた画像（`resource/UI/gameOverTitle.png`、仮素材）を表示し、その下に「コンティニュー」「タイトルへ」の項目の画像（`resource/UI/continueOption.png` / `toTitleOption.png`、仮素材）を並べる。ImGui を使わないため Release 構成でも表示される。
- W/S（↑/↓）で項目を選ぶ。端からさらに進めると反対側の端へ回り込む。最初はコンティニューを選んでいる。選んでいる項目は黄色で少し大きく、選んでいない項目は暗く表示する。
- SPACE で決定し、GAME へ戻る。コンティニューなら `ContinuePoint::isRequested` を立て、最後に通ったチェックポイントから始まる。タイトルへならタイトルから始まる。
- 「GAME OVER」と操作説明を ImGui で表示する。

### ContinuePoint（`objects/ContinuePoint.h`）

ゲームオーバー画面でコンティニューを選んだときに再開する位置。シーンは切り替えのたびに作り直されるため、`StageResult` と同じく `GameContext` に入れてシーンをまたいで渡す。

| 値 | 書き込む | 読み出す |
| --- | --- | --- |
| `railIndex` / `pointIndex` / `targetAliveStates` | GameScene（残機が 0 になった瞬間に、最後に通ったチェックポイントを書き込む。通っていなければ railIndex は -1） | GameScene（コンティニューで始めるとき） |
| `isRequested` | GameOverScene（コンティニューを選んだら true、タイトルへなら false） | GameScene（Play に入るときに見て、使ったら false に戻す） |
| `maxCombo` | GameScene（残機が 0 になった瞬間の最大連鎖数） | GameScene（チェックポイントからコンティニューで始めるとき） |
| `bossPhase` | GameScene（残機が 0 になった瞬間のボスの形態） | GameScene（コンティニューで始めるときに、その形態の最初の状態にする。`Boss::ResetToPhase()`） |

- コンティニューで始めるときは、残機を満タンにし、`ResetPlayState()` で全部を戻した後、タイトル・スタート台を飛ばし、チェックポイントの位置からレールに乗せて、的をチェックポイントを通った時点の状態に戻す（落下リスタートと同じ戻し方）。体力・敵・今の連鎖数・レールの塗りは最初の状態に戻り、最大連鎖数は引き継ぐ。
- チェックポイントを通る前に残機が尽きていたときは、レールの始点から始める。
- 再開した後にまたレールから落ちたときも、同じチェックポイントからやり直す。

---

## 4. Title（ステージ開始演出）

GameScene の中で「タイトル → カメラの回り込み → スタート台で準備 → 出発ゲートを開ける → レールへ乗り込む → プレイ」を進めるクラス群。
GameScene が直接触るのは StartSequence・DepartureDirector・ReturnJump で、残りのクラスはその内部で使う（スタート台 StartPlatform は GameScene が持ち、StartSequence にポインタを渡す）。

出発までの流れは、スプラトゥーン2 オクト・エキスパンションの「駅のホームを歩いて改札を通ると、ステージで GO! が出る」雰囲気を参考にした。改札・駅・ポイントの支払いなどの要素はそのまま使わず、「台の上を歩ける → 目印の上で出発の操作 → 3・2・1 でゲートが開く → レールへ乗り込む → GO!」という流れだけを取り入れた。
スタート台は、最終的に試し撃ち場（チュートリアル的な空間）にする予定。

### StartSequence（`Title/StartSequence.h/.cpp`）

開始演出の段階を管理する。段階は State パターンで、段階ごとのクラス（`Title/StartSequenceState.h/.cpp`。`StartSequence::State` を継承した、StartSequence の中で宣言したクラス）に分けてある。StartSequence は今の段階を1つだけ持ち、更新（`Update`）・描画（`Draw3D` / `Draw2D`）・外からの知らせ（`OnBoarded` / `OnDepartureBegan`）・問い合わせ（`IsPlayable()` など）を今の段階に任せる。次の段階へ進むかは段階自身が判定し、進むときは次の段階を戻り値で返す。段階に入った瞬間の処理（効果音・カメラワークの開始など）は `Enter()` に書く。StartSequence.cpp と StartSequenceState.cpp で共有する定数は `Title/StartSequenceInternal.h` にある。

#### 段階（状態クラス）

| 段階 | 内容 | 次の段階へ進む条件 |
| --- | --- | --- |
| `IdleState` | 何もしない（Edit モード中） | `Start()` が呼ばれる |
| `TitleState` | プレイヤーを正面から映し、カメラを左右にゆっくり揺らす。タイトルロゴ（3D モデル）と PRESS SPACE を表示する | SPACE を押す |
| `CameraTurnState` | カメラがプレイヤーの背後へ回り込む。タイトル表示は回り込みの進行に合わせて薄くなる | 回り込みが終わる |
| `StandbyState` | スタート台の上を動ける（出発ゲートは閉じている）。ゲートの前の目印に立つと「SPACE 出発する」を表示する | 目印の上で SPACE を押す |
| `GateOpenState` | ゲートのカウントダウン（3・2・1）でランプを1段ずつ点け、0 で遮断棒を上げる。ゲートを映すカメラ（GateCameraDirector）で寄る。プレイヤーは動けない | ゲートが開ききる。ゲートを開け始めた瞬間に始める出発の演出なら、すぐ `DepartureState` へ |
| `BoardingState` | また動けるようにする。開いたゲートをくぐってレールの始点へ歩くと乗る（出発台を使う演出なら、出発台の手前の線を越えると `DepartureState` へ） | `NotifyBoarded()` / `BeginDeparture()` が呼ばれる |
| `DepartureState` | 出発の演出でレールへ向かっている（プレイヤーは動けない） | `NotifyBoarded()` が呼ばれる |
| `PlayingState` | プレイ中。「GO!」を出す | なし |

#### 関数

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, SpriteCommon*, Input*, StartPlatform*)` | TitleLogo・TitleUI・StageIntroUI を生成し、出発ゲートを開け閉めするスタート台を受け取る |
| `Start(skipTitle)` | `Title` から始める。カメラワーク・タイトル表示・出発までの表示・出発ゲートも初期状態に戻す。`skipTitle` が true ならゲートは閉じたまますぐ `Playing` にする（カウントダウン・ゲートが開く演出は出さない。プレイヤーは GameScene 側でレールの始点に乗せる） |
| `StartFromStandby()` | タイトル・カメラの回り込みを飛ばして `Standby` から始める（BGM は鳴らさない）。初期状態への戻し方は `Start()` と同じ（`ResetForStart()`）。大ジャンプでスタート台へ戻ってきたときに使う |
| `Stop()` | `None` に戻す |
| `Update(float deltaTime, playerPosition)` | 段階ごとの処理と、次の段階への切り替えを行う。プレイヤーの座標はゲートの前にいるかの判定に使う |
| `NotifyBoarded()` | `Boarding` / `Departure` 中にプレイヤーがレールに乗ったら呼ぶ。「GO!」を出して `Playing` にする |
| `BeginDeparture()` | 出発の演出を始めたら呼ぶ。`Boarding` / `GateOpen` なら `Departure` にする（`GateOpen` からのときはゲートを映すカメラを止める） |
| `IsGateOpenTriggered()` | このフレームで目印の上で SPACE を押してゲートを開け始めたか |
| `IsOpeningGate()` / `IsDeparting()` | `GateOpen` / `Departure` か |
| `IsGateCameraActive()` / `CalculateGateCamera(gameplayCamera)` | ゲートを映すカメラが動いているか / その位置と向き |
| `UpdateLogo(pivot, gameplayRot)` | タイトルロゴをプレイヤーの位置・向きに合わせて配置する |
| `Draw3D()` | `Title` と `CameraTurn` の間だけタイトルロゴを描画する |
| `Draw2D()` | `Title` と `CameraTurn` の間だけ PRESS SPACE と「ESC ゲーム終了」を描画する。Edit 中以外は出発までの表示（StageIntroUI）も描画する。カウントダウンの数はスタート台から受け取って StageIntroUI に渡す |
| `IsPlayable()` | `Playing` なら true。GameScene はこれを見てゲーム処理を動かす |
| `IsControllingCamera()` | `Title` か `CameraTurn` なら true。GameScene はこれを見てカメラを上書きし、HUD を隠す |
| `IsPlayerMovable()` | `Standby` か `Boarding` なら true。GameScene はこれを見てスタート台の上でプレイヤーを動かす |
| `IsBoarding()` | `Boarding` なら true。GameScene はこれを見て、レールに乗った瞬間に `NotifyBoarded()` を呼ぶ |
| `CalculateCamera(pivot, gameplayPos, gameplayRot, outPos, outRot)` | 演出中のカメラ座標・向きを求める（TitleCameraDirector に任せる） |

- スタート・出発とジャンプはどちらも SPACE だが、押した瞬間に次の段階へ移ってプレイヤーを動かさないため、ジャンプしない。
- タイトルからレールに乗り込むまでは、敵・勝敗判定は動かない（射撃は試し撃ちとして、スタート台の上を動ける間だけ使える）。落下リスタートでは開始演出を挟まず、ゲートが開いたままの台の上から再開する。
- ゲートを映す画の位置は、調整項目（グループ `Title` の `gateCameraPosition` / `gateCameraTarget`。ゲートの中央の根元を原点に x: 右、y: 上、z: 前）で変えられる。

### GateCameraDirector（`Title/GateCameraDirector.h/.cpp`）

ゲートを開けるときのカメラワーク。ゲートを開け始めたら 0.5 秒でプレイ用カメラからゲートの斜め前の画へ寄せ、インクが柱を塗り上がる様子と遮断棒が跳ね上がる瞬間を見せる。開ききったら 0.3 秒その画で止めてから、0.6 秒でプレイ用カメラへ戻す。2 つの画を割合で混ぜるため、戻りきるとプレイ用カメラと一致する。

| 関数 | 内容 |
| --- | --- |
| `Reset()` / `BeginShot()` / `BeginReturn()` | 止める / ゲートへ寄せ始める / プレイ用カメラへ戻し始める |
| `Update(float)` / `IsActive()` | 進める / 動いている最中か |
| `Calculate(shotPosition, shotTarget, gameplayCamera)` | 演出中のカメラの位置と向き |

### Departure（`Title/Departure/`）

スタート台からステージのレールへ移るときの出発の演出。1 種類 1 クラス（`BaseDeparture` を継承）で作り、`DepartureDirector` が切り替える。使う演出は ImGui の「GameScene Debug」→「Departure」で選ぶ（調整項目 `departureStyle` に保存。初期値は CountdownFlip）。

| 種類（`DepartureStyle`） | 始まるとき | 内容 |
| --- | --- | --- |
| `Walk` | — | 演出なし。開いたゲートをくぐって自分で歩いてレールに乗る |
| `SuperJump` | 出発台の手前の線を越えたとき | 出発台で溜め、高さ 18 まで打ち上がって空からコースを見下ろし、レールの始点へ降りる。着地でヒットストップ・揺れ・放射ブラー |
| `InkDive` | 同上 | ゲートが開くと出発台にインク溜まりを塗る。頭から飛び込んで沈むと画面をインク（`InkBurst`）で覆い、晴れるとレールの始点から飛び出す |
| `Catapult` | 同上 | レールの始点で 3 回に分けて溜め、速さ 3 倍で飛び出す。視野角を一瞬広げ、放射ブラーをかける |
| `CountdownFlip` | ゲートを開け始めたとき | ゲートの 3・2・1 の合図（ランプが点く瞬間）に合わせて、合図のたびに身を沈めて溜め、カメラを背中へ寄せる。0（遮断棒が跳ね上がる瞬間）で前へ跳びながら前方宙返りを 1 回してレールの始点へ飛び乗り、「GO!」と同時に速さ 3 倍・視野角を広げる・放射ブラー・ヒットストップ |

| クラス | 内容 |
| --- | --- |
| `BaseDeparture` | 演出の基底クラス。`Begin()` / `Update()` / `IsFinished()` / `GetCameraPose()` を実装する。`Prepare()`（ゲートが開いた瞬間の準備）、`StartsWithGate()`（ゲートを開け始めた瞬間に始めるか）、`Reset()` は必要なときだけ上書きする。レールに乗せ終えたら `NotifyBoarded()` を呼ぶ |
| `DepartureContext` | 演出が動かす・参照するもの（Player・RailEditor・StartPlatform・InkEffectManager・ScreenImpact・SceneManager・カメラ）。GameScene が `MakeDepartureContext()` で作る |
| `DepartureDirector` | 種類ごとの演出を 1 つずつ持ち、`Prepare(style, context)` で選んで `Begin()` で始め、`Update()` で進める。`ConsumeBoarded()` でレールに乗せ終えたことを GameScene に知らせる。`UsesDeparturePad()` / `StartsWithGate(style)` で始め方を返す |

- 新しい演出を足すときは、`BaseDeparture` を継承したクラスを作り、`DepartureStyle`（`Count` の前）と `DepartureDirector::kStyleNames`、`DepartureDirector::Initialize()` に 1 行ずつ足す。
- 時間・高さ・カメラの位置は、各演出のヘッダーの定数で調整する。

### ReturnJump（`Title/ReturnJump.h/.cpp`）

ゴールの的を壊したあと、大ジャンプでスタート台へ戻る演出。作りは `SuperJumpDeparture` と同じで、`DepartureContext` を使ってプレイヤーの表示とカメラを動かす。

| 段階 | 時間 | 内容 |
| --- | --- | --- |
| `Wait` | 1.2 秒 | 壊れた的の破片を見せる間、プレイ用カメラのまま待つ（GameScene はこの間、破片・しぶきを 0.3 倍のスローにする） |
| `Charge` | 0.5 秒 | スタート台の方を向き、縦に縮んで横に広がって溜める。溜めきったら足元からしぶきを打ち上げ、画面を少し揺らして `Flight` へ |
| `Flight` | 3.0 秒 | 跳んだ位置からスタート台の出発位置（`StartPlatform::GetSpawnPosition()`）へ、高さ 35 の山なりで跳ぶ。上下の速さに応じて縦に伸ばし、跳ぶ向きの逆へしぶきを落とす。カメラは、跳んだ瞬間の画 → 後ろ 9・上 4 から追いかける画 → プレイ用カメラ（スタート台の上の画）の順に移す |
| `Finished` | — | 着地して終わった（演出をしていない） |

| 関数 | 内容 |
| --- | --- |
| `Begin(context)` | 演出を始める（跳ぶ位置と着地する位置・向きを決める） |
| `Update(deltaTime, gameplayCamera)` | 演出を進める。プレイヤーの行列更新の後に呼ぶ |
| `Reset()` | 途中で止める |
| `IsRunning()` / `IsWaiting()` | 演出の最中か / `Wait` の最中か |
| `GetCameraPose(outPose)` | 演出のカメラの位置と向き（カメラを動かしている最中なら true） |
| `ConsumeLaunched()` | このフレームで跳び上がったかを受け取る。GameScene はプレイヤーをスタート台の上へ移し、照準を戻し、「STAGE CLEAR!」を出す |
| `ConsumeLanded(outPosition)` | このフレームで着地したかを受け取る。GameScene は、最後のステージなら `StartStageClear()`、それ以外は `RestartFromReturnJump()` を呼ぶ |

### TitleCameraDirector（`Title/TitleCameraDirector.h/.cpp`）

タイトル中と回り込み中のカメラワークを計算する。

#### 計算方法

- プレイ用カメラ（レール追従カメラ）の位置を、プレイヤーを中心に Y 軸まわりに回転させて求める。向きのヨーにも同じ角度を足すため、常にプレイ時と同じ構図でプレイヤーを映す。
- タイトル中は回転角を 180°（正面）にし、`sin` で左右に揺らす。カメラとプレイヤーの距離は 0.6 倍にして、少し寄った画にする。
- 回り込み中は、開始した瞬間の角度から 0°（プレイ用カメラ）まで、距離の倍率を 0.6 から 1.0 まで、`Easing::EaseInOutCubic` で補間する。
- 回り込みが終わった時点で、プレイ用カメラと完全に一致する。

#### 関数

| 関数 | 内容 |
| --- | --- |
| `Reset()` | タイトル開始時の状態に戻す |
| `UpdateIdle(float)` | タイトル中の揺れを進める |
| `BeginTurn()` | 現在の揺れの角度から回り込みを始める |
| `UpdateTurn(float)` | 回り込みを進める |
| `IsTurnFinished()` | 回り込みが終わったら true |
| `GetTurnProgress()` | 回り込みの進行度（0〜1、イージング前） |
| `Calculate(...)` | 演出中のカメラ座標・向きを求める |

#### 調整用の定数

| 定数 | 値 | 内容 |
| --- | --- | --- |
| `kTurnDuration` | 2.0 | 回り込みにかける時間（秒） |
| `kTitleDistanceScale` | 0.6 | タイトル中のカメラ距離の倍率 |
| `kGameplayDistanceScale` | 1.0 | 回り込み終了時の距離の倍率 |
| `kSwayAmplitude` | 0.08 | タイトル中の揺れ幅（ラジアン、約 5°） |
| `kSwaySpeed` | 0.8 | 揺れの速さ |

### TitleLogo（`Title/TitleLogo.h/.cpp`）

タイトルロゴの 3D モデル（`resource/Title/title.obj`、立体文字）を表示する。

- タイトル中のカメラから見て、プレイヤーの奥の上空に、文字の正面をカメラへ向けて置く。
- プレイ用カメラ（プレイヤーの約 6 後ろ）よりさらに後ろに置くため、カメラが回り込み終わると自然に画面外へ外れる。
- 上下の傾きは使わず、常に直立させる。
- モデルの原点は文字の左下なので、文字列の中心が指定位置に来るようにずらして置く。
- SPACE を押すと、回り込むカメラにかぶらないよう消える。消え方は `logoHideMode` で選び、消え終わるまでの時間は消え方ごとに決まっている（下記 LogoHidePattern）。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*)` | モデルの読み込みと、調整項目の登録 |
| `Update(pivot, gameplayRotate)` | プレイヤーの位置とプレイ用カメラのヨーを基準に配置する |
| `Draw()` | 描画。消え終わった後は描画しない |
| `Reset()` | 表示状態に戻す |
| `BeginHide()` | 縮めて消す演出を始める |
| `UpdateHide(float)` | 縮めて消す演出を進める |

#### 調整項目（GlobalVariables、グループ `Title`）

Edit モードの Global Variables パネル、または `resource/GlobalVariables/Title.json` の書き換えで変更できる（JSON の書き換えは Play 中も反映される）。

| キー | 初期値 | 内容 |
| --- | --- | --- |
| `logoOffset` | (0, 4, 10) | 文字列の中心を置く位置。プレイヤーから見て x: 右、y: 上、z: 後ろ |
| `logoScale` | 1.5 | 表示スケール |
| `logoHideMode` | 3 | スタート後の消え方の番号（LogoHidePattern の表を参照）。範囲外の番号は JumpAway になる。SPACE を押した時点の値を使う |

### LogoHidePattern（`Title/LogoHidePattern.h/.cpp`）

タイトルロゴの消え方の種類と、その計算。TitleLogo から使う。

- `CalculateLogoHideEffect(type, progress)`：進行度（0〜1）から、ロゴの大きさの倍率・位置のずれ・追加の回転・α 値を求める。
- `GetLogoHideDuration(type)`：消え方ごとの、消え終わるまでの時間。動きの多い消え方ほど長い。
- `ToLogoHideType(int, defaultType)`：設定値の番号を種類に変換する。範囲外の番号は `defaultType`（TitleLogo では JumpAway）になる。

| 番号 | 種類 | 消え方 | 時間 |
| --- | --- | --- | --- |
| 1 | Squash | 縦に潰れて横線になり、横にも縮んで消える | 0.5 秒 |
| 2 | PopOut | 一瞬ふくらんでから、勢いよく縮む | 0.5 秒 |
| 3 | JumpAway | しゃがんで溜めてから、放物線を描いて奥へジャンプしていく（初期値） | 1.1 秒 |

### TitleUI（`Title/TitleUI.h/.cpp`）

タイトル中の 2D 表示。PRESS SPACE は専用の素材が無いため、既存のテクスチャを仮に使う。

| 表示 | テクスチャ | 位置・大きさ | 動き |
| --- | --- | --- | --- |
| PRESS SPACE | `resource/Title/pressSpace.png`（仮） | 画面上から 80% の高さ、360 × 60 | 濃さ 0.2〜1 で点滅＋フェード |
| ESC ゲーム終了 | `resource/UI/quitHint.png`（`tools/generate_help_texture.py` で生成） | 右上の角から 32 内側、340 × 64 | 濃さ 0.85＋フェード |

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Reset()` | 点滅の位相と表示の濃さを初期状態に戻す |
| `Update(float deltaTime, float visibility)` | 点滅を進め、`visibility`（0〜1）を全体の濃さとして掛ける |
| `Draw()` | 描画。濃さが 0 以下なら何もしない |

### StageIntroUI（`Title/StageIntroUI.h/.cpp`）

出発までの 2D 表示。スプライトで描くため、Release 構成でも表示される。
画像は `tools/generate_start_stage_assets.py` で生成する（文言・色はスクリプト先頭の定数で変えられる）。

| 表示 | テクスチャ | 位置・大きさ | 動き |
| --- | --- | --- | --- |
| 操作案内（SPACE 出発する） | `resource/UI/startPrompt.png` | 画面上から 78% の高さ、384 × 96 | ゲートの前に立つとふわっと出て、小さく上下に揺れる |
| カウントダウン（3・2・1） | `resource/UI/count1.png` 〜 `count3.png` | 画面上から 42% の高さ、240 × 240 | 数が変わった瞬間に 2 倍から 0.15 秒で飛び出すように収まり、0.25 秒表示した後、縮みながら 0.15 秒で消える |
| GO! | `resource/UI/go.png` | 画面上から 42% の高さ、480 × 240 | 1.8 倍から 0.25 秒で飛び出すように収まり、0.65 秒表示した後、広がりながら 0.3 秒で消える |

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Reset()` | 何も表示していない状態に戻す |
| `SetPromptVisible(bool)` | 操作案内を出すかどうか |
| `BeginGo()` | GO! を出す |
| `SetCountdown(int)` | ゲートのカウントダウンの数を伝える（毎フレーム呼ぶ。数が変わった瞬間にその数字を出す） |
| `Update(float)` / `Draw()` | 表示の動きを進める / 描画（見えていないものは描かない） |

### Easing（`Engine/Base/Easing.h`）

※ `Engine/` にあるが、Title のために追加したので記載する。

| 関数 | 内容 |
| --- | --- |
| `Easing::EaseInOutCubic(float t)` | ゆっくり動き出し、中盤で加速し、最後にゆっくり止まる 3 次関数 |
| `Easing::EaseInCubic(float t)` | ゆっくり動き出して、だんだん加速する |
| `Easing::EaseOutCubic(float t)` | 勢いよく動き出して、だんだん減速して止まる |
| `Easing::EaseInBack(float t)` | 一度逆方向へ少し戻ってから、加速して進む |
| `Easing::EaseOutBack(float t)` | 勢いよく進んで目標を少し行き過ぎてから、戻って止まる |

---

## 5. objects（ゲームオブジェクト）

### Enemy（`objects/Enemy.h/.cpp`）

雑魚敵。決まった方向に往復し、プレイヤーを見つけると撃ってくる。

#### 動き

| 項目 | 内容 |
| --- | --- |
| 見た目 | `EnemyBot/enemyBot.obj`（4本脚・一つ目・頭に砲台のロボット、赤色）、スケール 0.4 |
| 往復移動 | 基準座標を中心に、往復方向へ片側 5.0 まで、速度 3.0 で往復する |
| 検知 | プレイヤーとの距離が 25.0 以内なら検知中とし、プレイヤーの方を向く。検知していない間は進行方向を向く |
| 攻撃 | 検知中だけ撃つ。1 回撃つごとに、単発 → 3 方向拡散 → 追尾弾 の順で切り替える。撃ち方は State パターンで、攻撃ごとのクラス（`objects/EnemyAttackState.h/.cpp`。`EnemyAttackState` を継承）に任せる。各攻撃は撃ち方（`Fire()`）・発射間隔（`GetShotInterval()`）・次の攻撃（`CreateNext()`）を持つ |
| 体力 | 最大値は配置エディターで敵ごとに設定する（下限 1）。0 になると撃破され、描画されなくなる（破片・しぶき・閃光は EnemyManager が出す） |
| 予備動作 | 検知中に、撃つまでの残りが 0.4 秒（`kTelegraphTime`）を切ったら、撃つ瞬間へ向けて体を最大 1.25 倍にふくらませ、色を白へ最大 80% 寄せる（どちらも進み具合の2乗）。0.06 秒ごとに、ボスと同じ光の粒（`EmitBossCharge`）を体へ吸い込ませ、撃つ瞬間に届くようにする。枠の力の点滅より白く光らせる方を優先する |
| 当たったとき | 弾が当たるたびに体を一瞬つぶして戻す（`HitPunch`。モデルの原点が足元のため足は浮かない） |
| 撃破後 | 発射済みの弾は消えずに飛び続ける |

#### 攻撃の種類

| 種類 | 内容 | 弾速 | 発射間隔 |
| --- | --- | --- | --- |
| 単発（`SingleShotAttackState`） | 発射した瞬間のプレイヤー方向へ直進する | 18.0 | 1.2 秒 |
| 3 方向拡散（`SpreadShotAttackState`） | プレイヤー方向を中心に、左右へ約 12° ずつ開いた 3 発を同時に撃つ | 18.0 | 2.0 秒 |
| 追尾弾（`HomingShotAttackState`） | 発射後も毎フレーム、プレイヤー方向へ少しずつ向きを変える | 12.0 | 2.5 秒 |

- 弾（赤色）は初期化時に 16 発まとめて生成し、使い回す。寿命は 4 秒。弾の移動・追尾・寿命・当たり判定・描画は EnemyBulletPool に任せている（ボスと共用）。
- 弾は敵の中心より 0.5 上から発射する。

#### 関数

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, basePosition, patrolDirection, maxHp)` | モデルと弾 16 発の生成、初期状態への設定 |
| `Update(playerPosition, deltaTime)` | 弾の更新、往復移動、検知、発射、向きの更新。`deltaTime` が 0 なら動かずに表示だけ更新する |
| `Draw()` | 本体（生存中のみ）と、発射中の弾を描画する |
| `Reset()` | 位置・向き・体力・弾・攻撃の順番を初期状態に戻す |
| `TakeDamage(int)` | 体力を減らす。この攻撃で撃破されたら true を返す |
| `CheckHitToPlayer(playerSphere)` | 敵弾とプレイヤーの当たり判定。弾の境界球とプレイヤーの境界球が重なったら弾を消し、その数を返す |
| `SetBasePosition` / `SetPatrolDirection` / `SetMaxHp` | 配置エディターの編集を反映する |
| `GetPosition` / `IsAlive` / `GetHp` / `GetMaxHp` | 状態の取得 |
| `GetHitSphere()` | 本体のモデルの境界球を、今の位置・向き（Y軸回転）と表示スケール 0.4 で置いた球を取得する（当たり判定用。予備動作のふくらみ・当たったときのつぶれは含めない） |
| `SetInkEffect(inkEffect)` | 撃った弾の軌跡の粒と、予備動作の光の粒を出す演出を設定する |
| `IsDetectingPlayer` / `GetActiveBulletCount` | デバッグ表示用の取得 |

### Player（`objects/Player.h/.cpp`）

プレイヤー。スタート台の上では WASD・ジャンプで自由に動き、レールに乗ると自動で進む（レール上では WASD で動けず、射撃に専念させる）。体力を持つ。

移動は State パターンで、状態ごとのクラス（`objects/PlayerState.h/.cpp`。`Player::State` を継承した、Player の中で宣言したクラス）に分けてある。Player は今の状態を1つだけ持ち、`UpdateMovement()` の中身（ジャンプ・WASD 移動・着地判定）を今の状態に任せる。次の状態へ移るかは状態自身が判定し、移るときは次の状態を戻り値で返す。

| 状態 | 内容 | 次の状態 |
| --- | --- | --- |
| `RailRunState` | レールの上を足を着けて進む | SPACE で `RailHopState`、A / D（輪では W / S も）+ SPACE で並走レールがあれば `RailSwitchState` |
| `RailHopState` | レールに沿って進みながらその場で跳ねる（跳ねている高さを持つ） | 跳ねている途中に A / D（輪では W / S も）+ SPACE で並走レールがあれば `RailSwitchState`（空中から飛び移る）。レールの高さまで戻ったら `RailRunState`（そのフレームの SPACE と、覚えておいた SPACE も受け付ける） |
| `RailSwitchState` | 並走レール・終点で飛び移る先のレールへ 0.4 秒かけて山なりに寄せる（寄せ始めのずれを持つ）。飛ぶ方向へ体を傾ける | 寄せ終わったら `RailRunState`（そのフレームの SPACE と、覚えておいた SPACE も受け付ける） |
| `PlatformState` | スタート台の上を歩く（端から落ちないよう押し戻す） | SPACE・台の端から出たら `FallState`、台と重なったレールの上まで歩いたら `RailRunState` |
| `FallState` | レールの外でジャンプ・落下する（ゴール以外のレールの終点から飛び出したときもこの状態） | 台の上面に着地したら `PlatformState`、レールに着地したら `RailRunState` |

- `PlatformState` と `FallState` は、WASD 移動・重力・着地判定を共通の `OffRailState` にまとめてある。
- `RailHopState` と `RailSwitchState` は、着地の処理と先行入力（空中で押した SPACE を `kJumpBufferTime`（0.15 秒）だけ覚えておき、着地したフレームに受け付ける。早く押しすぎたものは捨てる）を共通の `RailAirborneState` にまとめてある。
- 跳ねている高さ・飛び移り中のずれは、今の状態が `GetRailOffset()` で返し、`UpdateBasePose()` でレール上の位置に足す。

#### 仕様

| 項目 | 内容 |
| --- | --- |
| 見た目 | `Player/player.obj`（インクタンクを背負いブラスターを構えたキャラクター、黄色）、スケール 0.3 |
| レール移動 | `railT_`（0〜1）を「制御点ごとの Speed × `railSpeed` × 経過時間」で進める。終端（1.0）で止まる。跳ねている間・飛び移っている間は 0.3 倍の速さで進む。ループするレールでは、進行度が 1 を越えたら越えた分を残して 0 へ回り、進み続ける。終点で飛び移る先のレール（`RailEditor::FindEndTransfer()`）が決めてあるレールでは、終点で並走レールへの飛び移りと同じ動きでそのレールへ移る。外から倍率を掛けられる（`SetRailSpeedRate()`。ボスの2形態目で使う） |
| 表示位置 | 基準位置（オンレール中はレール上の点、オフレール中は自由移動の座標）にそのまま立たせる |
| 体の向き | カメラの左右の向き（照準の方向）。レールが傾いていても体は直立させる。並走レールへ飛び移っている間だけ、飛ぶ方向（水平）へ頭を倒すように傾ける（飛び始めと着地で 0、真ん中で最大 0.35 ラジアン。`kRailSwitchLeanAngle`） |
| 体のつぶれ・伸び | 着地したフレームに縦へ 25% つぶれ（`kLandingSquashAmount`）、跳び上がったフレーム（跳ねる・飛び移る・台の上でのジャンプ）に縦へ 20% 伸び（`kTakeoffStretchAmount`）、0.25 秒で少し行き過ぎてから元の形に戻る。横は縦の変化の半分だけ逆に変える。足元を中心に変形する。当たり判定の境界球はモデルの行列から求めるため、変形・傾きに合わせて少し動く |
| 弾を撃ち出す位置 | 表示位置から 0.35 上（胸の高さ）。`GetMuzzlePosition()` で取得する |
| レール上のジャンプ | SPACE でレールに沿って進みながらその場で跳ねる（初速 5.0、重力 9.8。最高点は約 1.28m で、スタート台のゲートの柱（1.4m）を超えない。2026-12-06 に 6.0 から下げた）。A / D を押しながら SPACE で、押した方向の並走レール（水平 8.0・高さ 3.0 以内。跳ねている途中も、跳ねている高さを含まない足元のレールの位置から測る）へ 0.4 秒かけて山なりに飛び移る。跳ねている途中でも空中から飛び移れる。ループするレールの上では、W / S（カメラの前・後ろ）でも飛び移れる（輪の中心を見ていると、隣の輪が前後に来るため） |
| スタート台の上の移動 | WASD で、カメラ基準の水平方向へ 5.0 で動く。SPACE でジャンプ |
| レールに乗る | 台と重なったレールの始点へ歩く（高さの差 0.5 以内）か、落下中に「水平距離が `kOnRailHorizontalThreshold`（1.0）以内」かつ「前フレームより下へレールの高さを跨いだ」ら乗る |
| 体力 | 最大 100（`playerMaxHp`）の連続した値。敵弾が当たると弾のダメージの分だけ減り、1 秒間は無敵になる。被弾位置に火花パーティクルを出す。最後にダメージを受けてから `hpRegenStartDelay` 秒たつと、1 秒あたり `hpRegenSpeed` ずつ戻る |

#### 関数

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, paramGroup)` | モデルの生成と、調整項目 `railSpeed` の登録 |
| `Reset()` | レール先頭・オンレール・体力満タンの状態に戻す |
| `UpdateRailProgress(railEditor, isGameplayActive, deltaTime)` | プレイ可能かつオンレール中、かつ終端未到達のときだけレールを進める |
| `UpdateBasePose(railEditor)` | オンレール / オフレールに応じて、カメラ・プレイヤーの共通の基準位置と基準向きを求める |
| `UpdateTransform(cameraRotation, hopHeight, deltaTime)` | 表示位置と体の向き（飛び移っている間の傾きを含む）を求め、モデルの行列を更新する。着地・跳び上がりでの体のつぶれ・伸びもここで始めて進める（GameScene は枠の選択などでゆっくりにした経過時間 `worldDeltaTime` を渡す）。タイトル中の跳ね（`hopHeight`）は見た目だけに反映する |
| `UpdateInvincible(deltaTime)` | 無敵時間を進める |
| `TakeDamage(damage)` | 無敵中でなければ体力を `damage` 減らし、無敵時間を始める。減らしたら true を返す（GameScene が画面を揺らすのに使う） |
| `TakeContinuousDamage(damagePerSecond, deltaTime)` | 時間に応じて減り続けるダメージを受ける（無敵中でも減り、無敵時間は始めない。ボスが塗った輪に乗っている間に使う） |
| `UpdateRegeneration(deltaTime)` | 体力の自然回復を進める |
| `SetRailSpeedRate(rate)` | レールを進む速さに掛ける倍率を設定する |
| `StartOnPlatform(startPosition, startRotation)` | スタート台の上にオフレールの状態で立たせる（`Reset()` の後に呼ぶ） |
| `BoardRailStart(startT)` | レールの進行度 startT（省略時は 0 = 始点）にオンレールの状態で乗せる（出発の演出・途中からの Play 用。体力は残す） |
| `SetDirectedPose(position, rotate, scaleRate)` | 出発の演出中に、表示を演出が決めた位置・向き・大きさにする |
| `StartRailBoost(rate, duration)` | レールを進む速さを `rate` 倍にし、`duration` 秒かけて元に戻す |
| `UpdateMovement(input, railEditor, startPlatform, cameraForward, cameraRight, groundHeight, deltaTime)` | ジャンプ・WASD 移動・着地判定。スタート台の上に立たせ続け、出発ゲートが閉じている間はゲートより先へ進めない。地面まで落ちてリスタートが必要になったら true を返す |
| `GetHitSphere()` | モデルから求めたワールド座標系の境界球を取得する（当たり判定用） |
| `GetPosition` / `GetBasePosition` / `GetBaseRotation` | 表示位置・基準位置・基準向きの取得 |
| `GetMuzzlePosition()` | 弾を撃ち出す位置の取得 |
| `HasReachedGoal` / `IsDead` | ゴールのレール（`RailEditor::IsGoalRail()`）の終点で止まったか（ゴール以外のレールは終点で `UpdateRailProgress` がレールから外すため、ゴールのレールでだけ true になる。止まっている間はレールを塗らない）/ ゲームオーバーの判定用 |
| `IsGroundedOnRail()` | オンレールで足がレールに着いているか（跳ねている・飛び移っている途中は false。足元のしぶきに使う） |
| `CanSwitchRail()` | 並走レールへ飛び移れる状態か（足がレールに着いているとき・跳ねている途中は true。飛び移り方の案内を出すかに使う） |
| `GetHpRate()` | 体力の残りの割合（体力の表現に使う） |
| `GetRailT` / `IsOnRail` / `GetFreeVelocityY` / `GetHp` / `GetMaxHp` / `GetInvincibleTimer` | デバッグ表示用の取得 |

### PlayerBulletManager（`objects/PlayerBulletManager.h/.cpp`）

プレイヤーの弾の管理。

| 項目 | 内容 |
| --- | --- |
| 見た目 | `Sphere/sphere.obj`（インクの黄色・ライティングなし）。飛ぶ向きへ伸ばし、太さ 0.15×0.35・長さ 0.15×3.0 の筋にする（当たり判定はスケール 0.15 の球のまま） |
| 弾道 | 速度 40、寿命 2 秒。射程 10 まではまっすぐ飛び、重力を受けない。射程を過ぎると、勢いを 1 秒あたり 8 の割合で落としながら重力 40 で落ちる（射程の先へ進むのは最大 5 まで） |
| ばらつき | 撃つたびに狙う方向を、横に最大 0.008、縦に最大 0.003 ラジアンだけランダムにずらす |
| ダメージ | 敵 1 体に 1 発あたり 1 |
| 生成 | 初期化時に 24 発まとめて生成し、使い回す（連射 0.1 秒間隔・寿命 2 秒で同時に飛ぶのは最大 20 発）。命中・寿命切れ・着地した弾は未使用に戻る。未使用の弾が無いときは、撃つのが止まらないよう一番長く飛んでいる弾を使い回す |
| 試し撃ち | `canHit` を false にして撃った弾は、的・敵に当たらない |
| 着地 | 着地の処理（`SetLandingHandler()`）を渡しておくと、弾が面に着いたときに半径 0.5 のインクを塗り、弾を消す（GameScene はスタート台に塗り、しぶきを出す） |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*)` | 弾のモデルを読み込み、使い回す弾 24 発を生成する |
| `Fire(position, direction, canHit)` | 未使用の弾（無ければ一番長く飛んでいる弾）を使い、狙う方向を少しずらして 1 発発射する |
| `SetLandingHandler(handler)` | 弾が面に着いたかを調べてインクを塗る処理を渡す |
| `Move(deltaTime)` | 移動と生存時間の更新 |
| `CheckHit(sphere)` | 指定した境界球に重なる弾を 1 発探し、見つかればその弾を消して true を返す |
| `ConsumeHit()` | 前に呼んでから弾が何か（的・敵・ゴールの的・ボス・枠）に当たったかを返し、記録を消す（ヒットマーカー用） |
| `UpdateTransforms()` | 飛んでいる弾の描画用の行列を更新する |
| `Draw()` / `Clear()` | 描画 / すべての弾を未使用に戻す |
| `GetDamage()` | 弾 1 発のダメージ量を取得する |
| `GetAliveCount()` / `GetMaxCount()` / `GetPoolFullCount()` | 飛んでいる弾の数 / 使い回す弾の最大数 / 未使用の弾が無く飛んでいる弾を使い回して撃った回数を取得する（デバッグ表示用） |

### HomingShotManager（`objects/HomingShotManager.h/.cpp`）

サブウェポン（Q）の弾の管理。Q を押した瞬間に狙う的を決め、背中のタンクから3発の弾を飛ばす。

| 項目 | 内容 |
| --- | --- |
| 狙う的 | 生きている的（普通の的・鍵の的）と、現れていて壊れていないゴールの的のうち、プレイヤーから `homingShotRange`（25）以内で、画面に映っているもの（`CameraPoseMath::IsInView()`）を、プレイヤーに近い順に最大3つ。ほかのサブの弾がもう向かっている的は選ばない（ゴールの的は体力があるため選ぶ）。分かれ道の反対側の道の的も選ばない（`RailEditor::IsOnOppositeRoute()`。鍵の的は選ぶ）。ボス・敵は狙わない |
| 割り振り | 的が3つなら1発ずつ、2つなら近い方に2発、1つなら3発とも（i 番目の弾は近い順で i × 的の数 / 3 番目の的）。左へ開く弾ほど左にある的へ向かうよう並べ替える |
| 進路 | 3次ベジェ曲線。始点は背中のタンク（足元から 0.4 上、背中側へ 0.12）、終点は的の中心。弾は背中側へ 1.5 出て、左・上・右へ 2.5 開いてから、的の横（開く向きへ 1.5、プレイヤー側へ最大 4.0）から回り込んで的へ向かう |
| よける進路 | 撃つ瞬間に、開く向き（0・±0.45・±0.9 ラジアン）と広がり（1.0・1.6 倍）を変えた進路を順に試し、狙っていない生きている的（ゴールの的は撃つ瞬間の位置）の当たり判定（一番大きくなったときの半径 ＋ 0.3）に近づかない最初の進路を選ぶ。進路は 16 本の線分に分けて調べる。どれも近づいてしまうときは、近づく的の数が一番少ない進路にする |
| 着弾 | 撃ってから `homingShotFlightTime`（0.6 秒）で必ず的に着く。並走して動くゴールの的へ向かう弾は、毎フレーム、進路の終点と3番目の制御点を的が動いた分だけ動かす。普通の的・鍵の的は、生きていれば `TargetManager::DestroyTarget()` で壊す（破片・連鎖数は弾で壊したときと同じく GameScene が出す）。ゴールの的は `GoalTarget::TakeHit()` で体力を `homingShotGoalDamage`（1）減らし、来た向きへしぶきを跳ね返す（体力が 0 になったらクリア）。先に壊されていたら、その位置でしぶき 6 粒を出して消える。まわりの的は壊さない |
| 当たり判定 | 飛んでいる途中は何にも当たらない（狙っていない的・敵・ボス・スタート台はすり抜ける） |
| 見た目 | `SmoothSphere/smoothSphere.obj`（メインの弾と同じ黄色・ライティングなし）、スケール 0.2 を進む向きへ 1.8 倍に伸ばす。0.03 秒ごとに軌跡の粒（`EmitBulletTrail`）を出す |
| 生成 | 初期化時に 9 発（3 回分）まとめて生成し、使い回す。未使用の弾が 3 発無いときは撃たない |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, paramGroup)` | 弾のモデルを読み込み、使い回す弾を生成し、調整項目 `homingShotRange` / `homingShotFlightTime` / `homingShotGoalDamage` を登録する |
| `SetInkEffect(inkEffect)` | 軌跡の粒・しぶきを出す演出を設定する |
| `Fire(playerPosition, cameraForward, viewProjection, targets, goalTarget, enemies, railEditor)` | 狙う的を選んで3発撃つ。撃ったら true（狙える的が無い・弾が足りないときは false） |
| `Update(deltaTime, targets, goalTarget)` | 弾を進め、着いた弾の的を壊す・ゴールの的の体力を減らす（`TargetManager::Update()` の後、`GoalTarget::Update()` の前に呼ぶ） |
| `ConsumeHit()` | 前に呼んでから、着いた弾が的・ゴールの的・雑魚敵に当たったかを返し、記録を消す（ヒットマーカー用） |
| `Draw()` / `Clear()` | 飛んでいる弾を描画する / すべて消す |

- 狙う的・よける進路で見る的は、生きていて近づいて現れている的だけ（`TargetManager::IsTargetShootable()`）。

### InkTank（`objects/InkTank.h/.cpp`）

プレイヤーが背負っているインクタンク。メインの弾とサブウェポンで同じインクを使う。

| 項目 | 内容 |
| --- | --- |
| 容量 | `inkCapacity`（100）。やり直したとき（`ResetPlayState()`）に満タンに戻す |
| 使う量 | メインの弾1発で `inkMainShotCost`（2。撃ち続けると 5 秒で切れる）、サブウェポン1回で `inkHomingShotCost`（35。満タンから2回撃てる） |
| 戻り方 | プレイ中にレールに足が着いている間だけ、1 秒あたり `inkRegenSpeed`（50。空から満タンまで 2 秒）ずつ戻る。最後にインクを使ってから `inkRegenDelay`（0.5 秒）は戻らない。左クリックを押している間は、インクが足りなくて撃てていなくても戻らない（指を離してから 0.5 秒で戻り始める） |

| 関数 | 内容 |
| --- | --- |
| `Initialize(paramGroup)` / `Reset()` | 調整項目の登録 / 満タンに戻す |
| `Update(canRegenerate, isUsing, deltaTime)` | インクの戻りを進める（`canRegenerate`: レールに足が着いているか、`isUsing`: 左クリックを押しているか） |
| `CanAfford(amount)` / `TryConsume(amount)` | 指定した量が残っているか / 指定した量を使う（足りないときは使わずに false） |
| `GetRate()` / `GetMainShotCost()` / `GetHomingShotCost()` | 残りの割合 / メインの弾1発 / サブウェポン1回で使う量 |

### TargetManager（`objects/TargetManager.h/.cpp`）

的の管理。TargetEditor の配置データを的のリストに反映し、照準判定・弾との当たり判定・描画を行う。

| 項目 | 内容 |
| --- | --- |
| 見た目 | `Bullseye/bullseye.obj`（同心円の模様の円盤）、スケール 0.4（狙えているときは 0.6）。模様の面を常にカメラへ向ける |
| 照準判定 | 「カメラ → 的」の向きとカメラの前方ベクトルのなす角が `aimHitAngle` 以内で、弾の届く距離（レティクルの線の上の的と同じ奥行きの点までの、手元からの距離が `PlayerBulletManager::GetRange()` 以内）にあれば狙えている。的が大きくなり（当たり判定も同じ大きさ）、レティクルの中心ドットも赤くなる（Reticle を参照）。遠くの的は合わせても大きくならない |
| 狙えたときの拡大 | 見た目の大きさは、狙えている・いないの大きさ（0.6 / 0.4）へばね（強さ 400・減衰 20。臨界減衰の半分）で追わせ、弾むように大きくなり、外れたら弾むように戻す。当たり判定は今までどおり、狙えている・いないの大きさをそのまま使う |
| 現れ方 | Play 中は、カメラから 30（鍵の的は 40。目印・案内を出す 35 より遠く）まで近づいた的を、0.35 秒で 0 から弾むように大きくして現れさせる。現れる前は描かず、狙えず、弾も当たらず、サブウェポンも狙わない。一度現れたら離れても消さず、`Reset()` で現れる前に戻す。Edit モードでは全部の的をすぐに出す |
| 命中 | 弾と的の境界球が重なったら撃破し、火花パーティクルを出す。壊れた位置は `GetDestroyedPositions()` で受け取れる（GameScene が破片・しぶきの演出と連鎖数の加算に使う） |
| 鍵の的 | 壊すと出るレール（`unlockRailIndex`）を持つ的。普通の的の 1.5 倍の大きさにし、±12% で脈打たせて目を引く（当たり判定も同じ大きさ）。普通の的と同じ円盤に、明るい水色の輪・濃い青の真ん中・黄色い鍵の絵の画像を貼ったモデル（`Bullseye/keyTarget.obj`。画像は `tools/generate_key_target_texture.py` で生成）で描き、Target Editor の的の一覧に (Key: Rail N) と出す。同じレールを指定した的をすべて壊すとそのレールが出る |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, paramGroup, initialStageIndex)` | 調整項目 `aimHitAngle` の登録、TargetEditor の生成（全ステージの配置を読み込む） |
| `UpdateEditor()` | TargetEditor を更新し、個数・座標を的のリストに反映する。個数が変わったときだけ生成・削除する |
| `SetStageIndex(stageIndex)` | TargetEditor を指定のステージに切り替え、的のリストをそのステージの配置にして、すべて復活させる |
| `Update(cameraPosition, cameraForward, muzzlePosition, bullets, deltaTime)` | 照準判定・弾との当たり判定・行列の更新。`muzzlePosition`（手元）と弾の射程で、弾の届く距離にあるかを測る。いずれかの的を狙えていれば true を返す |
| `FindAimedTarget(cameraPosition, cameraForward, minDistance, outPosition, outDistance)` | レティクルで狙えている的のうち、カメラの前方に沿った距離が `minDistance` 以上で一番近いものの位置と距離を返す（弾を撃つ点の奥行きを、その的に合わせるのに使う） |
| `Reset()` / `Draw()` | 全ての的を復活させる / 生存している的を描画する |
| `GetAliveStates()` / `RestoreAliveStates(aliveStates)` | 的ごとの生存状態を取得する / 取得した状態に戻す（チェックポイント用） |
| `FillLockedRails(lockedRails)` | 生きている鍵の的が指定しているレールに true を入れる（範囲外のレールの指定は無視する） |
| `IsTargetShootable(index)` / `GetTargetPosition(index)` / `GetTargetMaxHitRadius(index)` | 指定した的が生きていて近づいて現れているか / 中心の座標 / 見た目が一番大きくなったとき（狙えている・鍵の的が一番ふくらんだとき）の当たり判定の半径（サブウェポンの狙う的・よける進路を決めるのに使う） |
| `IsKeyTarget(index)` | 指定した的が、壊すとレールが出る鍵の的か |
| `DestroyTarget(index)` | サブウェポンの弾が着いた的を壊し、壊れた位置を `GetDestroyedPositions()` に足す（`Update()` の後に呼ぶ）。生きていて壊したら true |
| `GetDestroyedPositions()` | 直前の `Update()` で壊れた的の座標の一覧を取得する |
| `GetUnlockedRails()` | 直前の `Update()` と、その後の `DestroyTarget()` で壊れた鍵の的の座標と、出たレールの番号の一覧を取得する（鍵の的からレールへ光の筋を飛ばすのに使う） |
| `GetTotalCount()` / `GetDestroyedCount()` | 的の総数 / 壊された的の数を取得する |
| `ConsumeFocusRequest(outPosition)` | Target Editor で Focus の操作があれば、選択中の的の位置を返す（GameScene が俯瞰カメラを寄せる） |

- Edit モードでは、Target Editor で選択中の的を黄色（1, 0.85, 0.1）で描く。
- Target Editor の選択中の的の編集欄の下に、生存フラグ（Alive）のチェックボックスを足す（`TargetEditor::SetSelectedTargetExtraUI()`）。

### GoalTarget（`objects/GoalTarget.h/.cpp`）

ゴールの的。ゴールのレールに乗ると現れ、プレイヤーより決まった距離だけ先をレールに沿って並走する。距離がいつも同じなので置いていかれず、壊し損ねることがない。普通の的より固く、体力を 0 にするとステージクリアになる。

| 項目 | 内容 |
| --- | --- |
| 見た目 | 普通の的と同じ円盤に、王冠ととげの付いた白黒の画像を貼った `Bullseye/goalTarget.obj`（`tools/generate_goal_target_texture.py` で生成。明るい部分を白にして、下の色がそのまま乗るようにした）、スケール 1.0（普通の的の 2.5 倍）。模様の面を常にカメラへ向ける。色は体力が満タンのとき黄色（1, 0.85, 0.2）で、減った割合に合わせて赤（1, 0.2, 0.25）へ近づける |
| 並走 | プレイヤーの進行度から、レールに沿って `goalTargetAheadDistance` 先の位置に置く。長い距離を一度に進めると曲がったところでずれるため、1.0 ずつ進めて実際に進んだ距離を引いていく。終点を越える分は、終点の進行方向へまっすぐ伸ばす（プレイヤーが終点で止まっても、的は先に離れたまま） |
| 高さ・揺れ | レールから `goalTargetHeight` 上に置き、左右に幅 2.0、上下に幅 0.8 で、違う速さでゆっくり揺らす |
| 命中 | 弾と境界球が重なるたびに、弾のダメージ分の体力を減らし、火花パーティクルを出し、円盤を一瞬つぶして戻す（`HitPunch`。当たり判定の大きさは変えない）。体力は `goalTargetMaxHp`（`Reset()` で読み直す） |
| 狙い | レティクルの方向が当たり判定の球を通れば狙えているとし、弾をその奥行きへ向けて撃つ（敵と同じ判定）。弾の届く距離にあればレティクルを赤くする |
| 出し入れ | ゴールのレールに乗っている間だけ並走する。乗っていないとき（跳ねて落ちたときなど）はその場に留める。`Reset()` で出ていない状態に戻す |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, paramGroup)` | モデルの生成と、調整項目 `goalTargetMaxHp` / `goalTargetAheadDistance` / `goalTargetHeight` の登録 |
| `Reset()` | 体力満タン・出ていない状態に戻す |
| `Update(railEditor, playerRailT, isOnGoalRail, cameraPosition, bullets, deltaTime)` | 並走する位置の更新と弾との当たり判定。`isOnGoalRail` が true になったら現れる |
| `FindAimed(cameraPosition, cameraForward, minDistance, outDistance)` | レティクルの方向が当たり判定の球を通っているか |
| `Draw()` | 現れていて壊れていないときに描画する |
| `IsDestroyed()` / `GetPosition()` | 壊れたか / 今の座標 |
| `IsShootable()` / `GetHitRadius()` | 現れていて壊れていないか / 当たり判定の球の半径（どちらもサブウェポンが使う） |
| `TakeHit(damage, splashDirection)` | 弾が1発当たったときに体力を減らし、火花としぶきを出す（体力が 0 で壊れる）。メインの弾は `Update()` の中で、サブウェポンの弾は着いたときに呼ぶ |

### Boss（`objects/Boss.h/.cpp`）

最後のステージ（ステージ4）のボス。ループするレールの輪の中心に浮かび、プレイヤーはその周りを回りながら撃つ。最後のステージ以外では何もせず、描画もしない。

| 項目 | 内容 |
| --- | --- |
| 見た目 | `Boss/boss.obj`（球の体にとげと一つ目を付けた仮のモデル。`tools/generate_boss_assets.py` で生成）。体の半径は表示スケール（`scale`）と同じ。一つ目をプレイヤーへ向け、上下にゆっくり揺れる |
| 当たり判定 | 体の球だけ（とげには当たらない）。レティクルの方向が球を通れば、弾を体の手前の面の奥行きへ向けて撃つ。弾の届く距離にあればレティクルを赤くする |
| 体力 | 形態ごとに持つ（1形態目 `phase1Hp`、2形態目 `phase2Hp`）。色は体力が満タンのとき 1形態目が黄色・2形態目が紫で、減った割合に合わせて赤へ近づく |
| 形態の切り替わり | 1形態目の体力が尽きると、倒れずに2形態目へ変わる。体力を2形態目の最大値に戻し、撃った弾を消し、`phaseChangeDuration` 秒かけて `phase2Rise` だけ上へ浮き上がる。この間は弾が当たらず、攻撃もしない |
| 攻撃 | プレイヤーが輪に乗っている間だけ、1 回の攻撃のあと `attackInterval`（2形態目は `phase2AttackInterval`）秒待って次を撃つ。1形態目は 連射 → 扇 → 追尾弾、2形態目は 連射 → 輪の塗り返し → 扇 → 追尾弾 → 輪の塗り返し |
| 予備動作 | 弾を撃つ前の `telegraphTime` 秒、体をふくらませて白く光らせ、撃った瞬間に戻す（連射の2発目以降と輪の塗り返しでは行わない。当たり判定の大きさは変えない） |
| 当たったとき | 弾が当たるたびに体を一瞬つぶして戻す（`HitPunch`。予備動作のふくらみに掛け合わせる。当たり判定の大きさは変えない） |
| 先読み | 前のフレームからの移動量でプレイヤーの水平方向の速さを求め、弾が届くころの位置を狙う（`leadRate` で強さを変える）。レールの上で跳ねると進みが遅くなるので避けられる |
| 2形態目のレール | 内側の輪（`phase2RailIndex` のレール）が現れ、輪を回る速さが `phase2RailSpeedRate` 倍になる（どちらも GameScene がボスの状態を読んで反映する） |

| 攻撃 | 内容 |
| --- | --- |
| 先読みの連射（Burst） | 先読みした位置へ、`burstInterval` 秒おきに `burstCount` 発（1 発ごとに狙い直す）。速さ `bulletSpeed`、ダメージ `bulletDamage` |
| 扇状の弾（Fan） | 先読みした向きを中心に、`fanAngle` ずつ開いた `fanCount` 発を同時に撃つ |
| 追尾弾（Homing） | 速さ `homingSpeed` の遅い弾が、`homingTurnRate` で向きを変えながら追う。ダメージ `homingDamage`。寿命 4 秒 |
| 輪の塗り返し（RingInk。2形態目だけ） | プレイヤーが乗っている輪を、`ringWarnTime` 秒の予告（白く点滅）のあと `ringDangerTime` 秒のあいだ赤く塗る。塗られた輪に乗っている間、1 秒あたり `ringDamagePerSecond` のダメージを受ける。弾の攻撃とは別に時間を進める |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*)` | モデルと弾（32 発）の生成、調整項目の登録 |
| `Reset()` / `ResetToPhase(phase)` | 1形態目の最初の状態に戻す / 指定した形態の最初の状態にする（コンティニュー用） |
| `ResetAttack()` | 体力は残したまま、撃った弾と輪の塗り返しを消し、攻撃を最初の待ち時間からやり直す |
| `Update(isBossStage, playerPosition, bullets, canBeHit, canAttack, playerRailIndex, deltaTime)` | 位置・向き・攻撃の更新と、プレイヤーの弾との当たり判定 |
| `FindAimed(cameraPosition, cameraForward, minDistance, outDistance)` | レティクルの方向が体の球を通っているか（距離は手前の面まで） |
| `CheckHitToPlayer(playerSphere)` | ボスの弾とプレイヤーの当たり判定。命中した弾のダメージ（複数なら一番大きいもの）を返す |
| `UpdateDefeated(deltaTime)` / `Vanish()` | 倒されてから消えるまで、体を震わせて白く点滅させる / 体を消す |
| `IsActive()` / `IsDefeated()` / `IsShown()` | まだ倒されていないか / 倒されたか / 体がまだ消えていないか |
| `GetPhase()` / `IsSecondPhase()` / `ConsumePhaseChanged()` | 今の形態 / 2形態目か / このフレームで2形態目に変わり始めたか（1 回読むと消える） |
| `GetPhase2RailIndex()` / `GetRailSpeedRate()` | 2形態目で現れる輪のレールの番号 / 今の形態で輪を回る速さに掛ける倍率 |
| `GetRingAttackState()` / `GetRingAttackRailIndex()` / `GetRingAttackColor()` / `GetRingAttackTintRate()` / `GetRingDamagePerSecond()` | 輪の塗り返しの段階（None / Warning / Danger）・対象のレール・輪の色を寄せる先の色と割合・1 秒あたりのダメージ |
| `GetHp()` / `GetMaxHp()` / `GetPosition()` / `GetBodyRadius()` / `GetActiveBulletCount()` | 今の形態の体力と最大値 / 体の中心 / 体の半径 / 飛んでいる弾の数 |

#### GlobalVariables の調整項目（グループ `Boss`）

`resource/GlobalVariables/Boss.json` に保存される（Global Variables パネルの Save で上書きする）。

| キー | 初期値 | 内容 |
| --- | --- | --- |
| `phase1Hp` / `phase2Hp` | 120 / 160 | 形態ごとの体力（次に戦い直したときから反映される） |
| `position` | (-60, 6.5, 0) | 体の中心を置く位置 |
| `scale` | 3.0 | 表示スケール（体の半径） |
| `bobAmplitude` / `bobSpeed` | 0.4 / 1.2 | 上下の揺れの幅・速さ |
| `attackInterval` / `phase2AttackInterval` | 1.6 / 1.1 | 攻撃の間隔（秒） |
| `telegraphTime` | 0.7 | 弾を撃つ前の予備動作の時間（秒。0 で予備動作なし） |
| `bulletSpeed` / `bulletDamage` | 16.0 / 30 | 連射・扇の弾の速さ・ダメージ |
| `burstCount` / `burstInterval` | 3 / 0.25 | 連射の弾数・間隔（秒） |
| `fanCount` / `fanAngle` | 5 / 0.12 | 扇の弾数・隣の弾との角度（ラジアン） |
| `homingSpeed` / `homingTurnRate` / `homingDamage` | 9.0 / 1.2 / 40 | 追尾弾の速さ・曲がりやすさ・ダメージ |
| `leadRate` | 1.0 | 先読みの強さ（0 で撃った瞬間の位置を狙う） |
| `phaseChangeDuration` / `phase2Rise` | 2.0 / 1.0 | 2形態目へ変わる演出の時間（秒）/ 上へ上げる量 |
| `phase2RailSpeedRate` / `phase2RailIndex` | 1.25 / 2 | 2形態目で輪を回る速さに掛ける倍率 / 現れる輪のレールの番号 |
| `ringWarnTime` / `ringDangerTime` / `ringDamagePerSecond` | 1.5 / 2.5 / 35 | 輪の塗り返しの予告の時間・攻撃中の時間（秒）・1 秒あたりのダメージ |

### MidBoss（`objects/MidBoss.h/.cpp`）

ステージ3の中ボス。ゴールのレールに乗ると現れ、ゴールの的と同じくプレイヤーより決まった距離だけ先をレールに沿って飛び、逃げながら後ろへ弾を撃ってくる。最後のステージのボスと戦い方が重ならないよう、輪を回るのではなく追いかける戦いにした。ステージ3以外では何もせず、描画もしない。

| 項目 | 内容 |
| --- | --- |
| 見た目 | ボスと同じ `Boss/boss.obj` を、スケール `scale`（1.6）で出す。色は体力が満タンのとき緑（0.35, 0.95, 0.55）で、減った割合に合わせて赤（1, 0.2, 0.25）へ近づく。一つ目をプレイヤーへ向ける |
| 先を飛ぶ | プレイヤーの進行度から、レールに沿って `aheadDistance` 先の位置に置く（ゴールの的と同じ求め方。終点を越える分は終点の進行方向へまっすぐ伸ばすため、プレイヤーが終点で止まった後も先に浮かんだまま撃ち続ける）。レールから `height` 上に置き、左右に幅 2.5、上下に幅 0.6 で、違う速さでゆっくり揺らす。高さは、戦っている間に出る枠（高さ 1.6・上下の幅 1.1）より上にして、中ボスを狙った弾が枠に当たりにくくしている。枠はプレイヤーの 14 先に出るため、出た直後は中ボスより奥にあり、近づくと中ボスの手前に来る |
| 攻撃 | ボスの1形態目と同じく 連射 → 扇 → 追尾弾 の順で、1 回の攻撃のあと `attackInterval` 秒待って次を撃つ。撃つ前の `telegraphTime` 秒は体をふくらませて白く光らせ、光の粒を吸い込ませる。先読みの仕方もボスと同じ。プレイヤーがゴールのレールに乗っていて、プレイ可能な間だけ攻撃する |
| 当たり判定・狙い | 体の球だけ（とげには当たらない）。レティクルの方向が球を通れば、弾を体の手前の面の奥行きへ向けて撃つ。弾の届く距離にあればレティクルを赤くする。サブウェポン（Q）の狙いには入れていない（ボスと同じ） |
| 当たったとき | 弾が当たるたびに体を一瞬つぶして戻す（`HitPunch`。ボスと同じ） |
| 倒したとき | 体力が 0 になったら撃った弾を消して体を描かなくなる。破片・ヒットストップ・大ジャンプは GameScene がゴールの的を壊したときと同じ処理で出す |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*)` | モデルと弾（32 発）の生成、調整項目の登録 |
| `Reset()` | 体力満タン・出ていない状態に戻し、撃った弾を消す |
| `Update(isMidBossStage, railEditor, playerRailT, isOnGoalRail, playerPosition, bullets, canBeHit, deltaTime)` | 先を飛ぶ位置・向き・攻撃の更新と、プレイヤーの弾との当たり判定。`isOnGoalRail` が true になったら現れる |
| `FindAimed(cameraPosition, cameraForward, minDistance, outDistance)` | レティクルの方向が体の球を通っているか（距離は手前の面まで） |
| `CheckHitToPlayer(playerSphere)` | 中ボスの弾とプレイヤーの当たり判定。命中した弾のダメージ（複数なら一番大きいもの）を返す |
| `Draw()` | ステージ3で、現れていて倒されていないときに体を描き、撃った弾を描く |
| `IsAppeared()` / `IsActive()` / `IsDefeated()` | 現れたか / 現れていてまだ倒されていないか / 倒されたか |
| `GetPosition()` / `GetHp()` / `GetMaxHp()` | 体の中心 / 体力と最大値 |

#### GlobalVariables の調整項目（グループ `MidBoss`）

`resource/GlobalVariables/MidBoss.json` に保存される（Global Variables パネルの Save で上書きする）。

| キー | 初期値 | 内容 |
| --- | --- | --- |
| `maxHp` | 60 | 体力（次にやり直したときから反映される） |
| `aheadDistance` / `height` | 10.0 / 3.5 | プレイヤーより先を飛ぶ距離（レールに沿った距離）/ レールからの高さ。手元から体の表面までが、弾がまっすぐ飛ぶ射程（10）におよそ収まるようにしている（14 / 4.0 では 12〜14 離れて届かなかった） |
| `scale` | 1.6 | 表示スケール（体の半径） |
| `attackInterval` / `telegraphTime` | 1.8 / 0.7 | 攻撃の間隔・予備動作の時間（秒） |
| `bulletSpeed` / `bulletDamage` | 12.0 / 25 | 連射・扇の弾の速さ・ダメージ |
| `burstCount` / `burstInterval` | 3 / 0.25 | 連射の弾数・間隔（秒） |
| `fanCount` / `fanAngle` | 5 / 0.12 | 扇の弾数・隣の弾との角度（ラジアン） |
| `homingSpeed` / `homingTurnRate` / `homingDamage` | 8.0 / 1.2 / 35 | 追尾弾の速さ・曲がりやすさ・ダメージ |
| `leadRate` | 1.0 | 先読みの強さ（0 で撃った瞬間の位置を狙う） |

### EnemyBulletPool（`objects/EnemyBulletPool.h/.cpp`）

敵の弾の使い回し。Enemy・Boss・MidBoss で共用する。初期化時に決めた数だけ弾を作り、未使用の弾を使い回す。弾は等速でまっすぐ飛び、追尾弾は毎フレーム少しずつプレイヤーの方へ向きを変える。決めた時間がたつと未使用に戻る。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, settings)` | 弾のモデル（`Sphere/sphere.obj`）の読み込みと、使い回す弾の生成。`Settings` で数・大きさ・寿命・追尾の曲がりやすさ・色を決める |
| `Fire(spawnPosition, direction, speed, isHoming, damage)` | 未使用の弾を 1 発撃つ（未使用の弾が無いときは何もしない）。`damage` は省略できる |
| `Update(playerPosition, deltaTime)` | 移動・追尾の向き補正・寿命切れの判定・行列の更新。`deltaTime` が 0 なら表示だけ更新する |
| `CheckHitToPlayer(playerSphere, outMaxDamage)` | 弾とプレイヤーの当たり判定。当たった弾を未使用に戻し、その数を返す。`outMaxDamage` を渡すと、当たった弾のうち一番大きいダメージを入れる |
| `Clear()` / `Draw()` / `GetActiveCount()` / `SetHomingTurnRate(rate)` | すべて未使用に戻す / 描画 / 飛んでいる弾の数 / 追尾の曲がりやすさを変える |

### EnemyManager（`objects/EnemyManager.h/.cpp`）

雑魚敵の管理。EnemyEditor の配置データを敵のリストに反映し、更新・当たり判定・描画をまとめて行う。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, initialStageIndex)` | EnemyEditor の生成（全ステージの配置を読み込む） |
| `UpdateEditor()` | EnemyEditor を更新し、座標・往復方向・体力を敵のリストに反映する。体数が変わったときだけ生成・削除する |
| `SetStageIndex(stageIndex)` | EnemyEditor を指定のステージに切り替え、敵のリストをそのステージの配置にして、すべて初期状態に戻す |
| `Update(playerPosition, deltaTime)` | 全ての敵を更新する |
| `CheckHitToPlayer(playerSphere)` | 全ての敵の弾とプレイヤーの当たり判定。命中した弾の合計数を返す |
| `CheckHitByBullets(bullets)` | プレイヤーの弾と敵本体の当たり判定。当たった敵の体力を減らし、火花パーティクルを出す。倒したら、体の中心から破片・しぶき・閃光（`InkEffectManager::EmitEnemyBreak()`）を出す（サブウェポンの `DamageEnemy()` も同じ） |
| `ConsumeDefeated()` | 前に呼んでから敵を倒したかを返し、記録を消す（GameScene が倒した瞬間の揺れ・ヒットマーカーに使う） |
| `FindAimedEnemy(cameraPosition, cameraForward, minDistance, outPosition, outDistance)` | カメラの前方へ伸ばした線が当たり判定の球を通る敵のうち、カメラの前方に沿った距離が `minDistance` 以上で一番手前のものの中心と距離を返す（弾を撃つ点の奥行きを、その敵に合わせるのに使う） |
| `Reset()` / `Draw()` | 全ての敵を初期状態に戻す / 描画する |
| `ShowDebugInfo()` | 生存数・弾の数・体ごとの体力を表示する（ImGui がある構成のみ） |

### HitPunch（`objects/HitPunch.h`）

弾が当たるたびに体を一瞬つぶし、少し行き過ぎてから元の形に戻す変形。見た目の大きさに掛ける倍率だけを返し、当たり判定には使わない。Enemy・GoalTarget・Boss・MidBoss が持つ。

| 項目 | 内容 |
| --- | --- |
| 変形 | 当たった瞬間に高さを 85%（`kSquashAmount` 0.15）にし、横・奥行きは縮んだ割合の半分だけ広げる。0.18 秒（`kDuration`）で `EaseOutBack` で戻す（少し縦に伸びすぎてから収まる） |
| 連射 | 当たるたびに最初からやり直す。連射の間隔（0.1 秒）より戻る時間が長いため、当て続けると震えて見える |

| 関数 | 内容 |
| --- | --- |
| `Start()` / `Reset()` / `Update(deltaTime)` | 一番つぶれた形から戻し始める / 止める / 戻していく |
| `GetHeightRate()` / `GetWidthRate()` | 縦 / 横・奥行きの大きさに掛ける倍率 |

### Ground（`objects/Ground.h/.cpp`）

雲海の地面。起伏のある雲の板（`CloudSea/cloudSurface.obj`）と、その上に雲と同じ形で重ねた半透明の霧の層 4 枚（`CloudSea/fogSurface.obj`）を、X 軸に -90° 回して水平にして格子状に並べる。1 枚の 1 辺は 20、雲の高さは -3.0 で一定。

- 格子の向きと位置の基準はレールの開始地点に合わせる。タイルはカメラの真下のマスを中心に、前後左右へ 5 枚ずつ（1 層 11×11 = 121 枚）並べる。
- カメラの真下のマスが変わったときだけ並べ直す。タイルは必ずマスの中心に置くので、並べ直しても雲の起伏・霧の模様は動いて見えない。
- カメラから水平に `kDrawRadius`（100。カメラの遠平面の初期値と同じ）以内には必ずタイルがある。枚数が足りているかは `static_assert` で確かめている。
- タイルは 1 枚 4608 ポリゴンと重いため、描画のたびにカメラの視錐台に映るマスを求め、映らないマスは雲も霧も描かない（`UpdateTileVisibility()`）。マスを雲と霧の層ごと囲む球（半径約 14.2）が、視錐台の 6 面のどれかより外にあれば映らないとみなす。雲と霧の層で同じマスは同じ添字なので、`Draw()` で 1 回求めて `DrawFog()` でも使う。
- タイルの行列（逆行列の計算を含む）は並べ直したときだけ求め、毎フレームはカメラの設定だけ行う。
- 地面の切れ目が見えないよう、カメラからの距離が `horizonFadeStart`（初期値 45）から `horizonFadeEnd`（初期値 95）の間で、雲と霧の色をその方向に見える空（スカイボックス）の色へ少しずつ近づける。どちらも GlobalVariables の調整項目で、End は `kDrawRadius`（100）を超えないよう制限する。処理は Obj3D のピクセルシェーダーにあり、マテリアルの `distanceFadeStart` / `distanceFadeEnd` で距離を決める。地面のタイルは `Obj3D::SetUseSceneDistanceFade(false)` で全オブジェクト共通の距離を使わず、この独自の距離を使う。
- 地面以外の 3D オブジェクト（レール・スタート台・的・敵など）は、`Obj3dCommon::SetSceneDistanceFade()` の全オブジェクト共通の距離を `Obj3D::Draw()` で毎回マテリアルに書き込む。GameScene は Play 中だけ調整項目 `objectFadeStart`（初期値 60）〜 `objectFadeEnd`（初期値 95。カメラの遠平面を超えないよう制限）を設定し、Edit 中と他のシーンでは 0（溶け込ませない）にする（`GameScene::UpdateSceneDistanceFade()`）。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, startPosition, forward, paramGroup)` | 雲と霧のタイルを生成し、格子の基準の位置と向きを決める |
| `Update(deltaTime)` | カメラの真下を中心にした並べ直し（並べ直したときだけ行列を更新）・雲の起伏のうねり・霧の UV スクロール |
| `Draw()` / `DrawFog()` | 映るマスを求めて雲を描く / 同じ結果で霧を描く（半透明なので 3D オブジェクトの最後に描く。必ず `Draw()` の後に呼ぶ） |
| `GetHeight()` | 地面の高さを取得する（落下リスタートの判定に使う） |

### StartPlatform（`objects/StartPlatform.h`、`objects/StartPlatform*.cpp`）

ワールドに固定して置くスタート台（ステージ選択の場所）と、台の上に立てる4つの出発ゲート。プレイヤーは台の真ん中から始まり、行きたいステージのゲートを開けてからレールへ乗る。台・柱・梁はインクで塗れる。

| ファイル | 内容 |
| --- | --- |
| `StartPlatform.cpp` | 台とゲートの本体。部品の生成と配置（`Initialize()` / `PlaceParts()`）・ゲートの開閉（`ResetGate()` / `BeginOpenGate()` / `OpenGateImmediately()` など）・通路の壁（`HoldBarrier()` / `ReleaseBarrierHold()` など）・位置の取得（`GetRailStartPosition()` / `GetDeparturePadPosition()` など）・動きと描画（`Update()` / `Draw()` / `DrawEffects()`） |
| `StartPlatformInk.cpp` | 台の上面と柱・梁にインクを塗る処理。`PaintInk()` / `TryLandInk()` / `ClearInk()` / `PaintClearedGateFloors()` / `FlushInk()` / `PaintGateInk()` / `GetInkClimbHeight()` |
| `StartPlatformCollision.cpp` | 範囲の判定（`IsInsideTop()` / `IsPastDepartureLine()` / `FindGateArea()` / `IsInFrontOfPlaySessionClosedGate()` など）・押し戻し（`ClampBehindClosedGate()` / `ClampInsideTop()`）・カメラ用のレイ判定（`Raycast()` と、その中で使う `RaycastGates()` / `RaycastBarriers()` / `RaycastBox()` / `RaycastOrientedBox()`） |
| `StartPlatformInternal.h` | 上の 3 つのファイルで共通して使う定数（`kHalf` / `kPillarSides` / `kPillarCount`） |

| 部品 | モデル | 内容 |
| --- | --- | --- |
| 台 | `StartPlatform/startPlatformPaint.obj` | 真上から見て「凸」の形。一辺 16.0 の正方形の部分と、後ろの辺の真ん中から後ろへ伸ばした幅 6.0・長さ 8.0 の通路の、2 つの灰色の箱（厚み 1.0）。上面の中央は (-4.8, 0, 0)、正面は +X（`kTopCenter` / `kFrontDirection`）。塗りテクスチャは正方形の部分 1024、通路 512 |
| ゲート | 下の 4 つの部品 | 正面・右・左の辺と、通路の先の辺から 4.1 手前に 1 つずつ立てる（幅 6.0）。番号はステージの番号と同じ（0: 正面 = ステージ1、1: 右 = ステージ2、2: 左 = ステージ3、3: 後ろ = 最後のステージ） |
| ゲートの柱・梁 | `gatePillarPaint.obj` / `gateBeamPaint.obj` | ゲートの幅の両端に高さ 1.4 の柱を立て、上に梁を渡す。塗りテクスチャはゲートごとに柱 256、梁 1024 |
| ランプ | `StartPlatform/startPlatform.obj`（-1〜1 の立方体） | 左右の柱の手前側の面に 3 段ずつ。消えているときは暗い青、点くと明るい緑（光源の影響を受けない）。開けていないゲートは、クリアしたステージなら緑、まだ開けられない（最後のステージ）なら暗い赤のままにする |
| 遮断棒 | 同上 | 柱の間をふさぐ黄色の棒。開くと高さ 0.45 から 1.25 まで上がる |
| 足元の目印 | `StartPlatform/ring.obj`（輪の画像を貼った板） | 各ゲートの 0.9 手前に置く黄色の輪（半径 0.5）。点滅させ、どれかのゲートを開け始めたら消す。まだ開けられないゲートには出さない |
| 出発台の目印 | 同上 | 開けたゲートの 1.6 先に置く黄色の輪（半径 0.7）。出発台を使う演出のときだけ、ゲートが開いてから演出を始めるまで点滅させる |
| 出発の輪 | 同上 | レールに乗り込んだ瞬間に足元から広げる黄色の輪。0.6 秒で半径 0.3 から 2.4 まで広がりながら消える |
| ゲートの看板 | `StartPlatform/gateSign1.obj`〜`gateSign4.obj`（画像を貼った板。`tools/generate_gate_sign_assets.py` で生成） | 各ゲートの梁の上（すき間 0.05）に、幅 3.2・高さ 0.8 の看板を、台の内側へ文字を向けて立てる。「STAGE 1」「STAGE 2」「STAGE 3」「FINAL」の白い文字で、縁の色はステージ1〜3が通路の壁と同じ色（オレンジ・水色・紫）、最後のステージは赤。光源の影響を受けない。カメラのめり込み防止では厚み 0.04 の箱として調べる |

- プレイヤーの開始位置は、上面の真ん中。
- 各ステージのレールの始点は、ゲートの先の辺から 1.5 手前（`GetRailStartPosition(gateIndex)`）に置く。正面 (1.7, 0, 0)、右 (-4.8, 0, -6.5)、左 (-4.8, 0, 6.5)、後ろ (-19.3, 0, 0)。ステージ1のレールは今の位置のままでこの位置に合う。
- ゲートを開け始めると、目印から左右の柱へ床の上をインクが走り（0.45 秒）、そこから 3・2・1 のカウントダウン（0.6 秒間隔）の合図のたびに、インクが柱を一段ずつ一気に塗り上がってランプを 1 段点ける。1 の後に柱の上まで塗り上がって梁を塗り、0 の合図で遮断棒が 0.45 秒で跳ね上がる（開け始めてから遮断棒まで 2.5 秒）。開けられるのは一度に 1 つ（`GetSelectedGateIndex()`）。
- 塗りは `PaintCanvas`（Engine）の UV 空間ペイントで、塗りたい点をワールド座標の球として予約し、`FlushInk()` で 1 フレーム 1 回テクスチャに描き込む。インクの縁はノイズでぎざぎざにし、法線を塗りの高さから求めて盛り上がって見せる。
- 閉じているゲートごとに、ゲートの 0.25 手前の線より先へ押し戻す（台の外やジャンプ中でも）。この線はレールに乗れる距離（`Player::kOnRailHorizontalThreshold`）に入らない位置にあり、`static_assert` で確かめている。
- 台の上を歩いている間は、正方形の部分か通路のうち近い方の範囲（端から 0.3 内側）に押し戻す。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*, const StageProgress*)` | 台・ゲート・目印・輪・看板のモデルの生成と、決まった位置への配置 |
| `ResetGate()` / `BeginOpenGate(gateIndex)` / `IsGateOpened()` | ゲートをすべて閉じる（選んでいるゲートは今のステージのゲートに戻す）/ 指定したゲートを開け始める / 開ききったか |
| `GetSelectedGateIndex()` | 開けている（最後に開けた）ゲートの番号 |
| `GetRailStartPosition(gateIndex)` / `GetGateDirection(gateIndex)` | そのゲートの先のステージの、レールの始点を置く位置 / ゲートから出ていく向き |
| `GetCountdownNumber()` / `GetCountdownCount()` | 今出しているカウントダウンの数（出していないときは 0） / 最初に出す数（3） |
| `IsBarBurstTriggered()` / `HasBarStarted()` | このフレームで遮断棒が跳ね上がり始めたか / 跳ね上がり始めたか（0 になったか） |
| `GetGateBurstPosition()` / `GateLocalToWorld(local)` | 開けているゲートの遮断棒からインクを飛び散らせる位置 / 開けているゲートの根元を原点にした座標をワールド座標に変換 |
| `SetDeparturePadVisible(bool)` / `GetDeparturePadPosition()` / `IsPastDepartureLine(position)` | 出発台の目印を出すか / 出発台の中央 / 出発台の手前の線を越えたか（どれも開けているゲートのもの） |
| `EmitLaunchRing(position)` | 足元から出発の輪を広げる |
| `PaintInk(position, radius)` / `TryLandInk(from, to, radius, landed)` | 台の上面にインクを塗る（通路の上なら通路の塗りテクスチャ）/ 落ちてくる弾・しぶきが上面に着いたら塗る |
| `ClearInk()` / `FlushInk()` | 塗ったインクを消す / 予約したインクをテクスチャに描き込む |
| `Update(float)` | ランプ・遮断棒・目印・輪の動きを進める |
| `Draw()` / `DrawEffects()` | 台とゲートを描画 / 半透明の目印と輪を描画（3D オブジェクトの最後のほうで呼ぶ） |
| `IsInsideTop(position)` / `GetTopHeight()` | 上面（正方形の部分か通路）の範囲に入っているか / 上面の高さ（Player が台の上に立たせるのに使う） |
| `Raycast(origin, direction, maxDistance, radius)` | 台の本体（正方形の部分と通路）を各面から `radius` だけ広げた直方体と、通路に立っている壁の台の中央側の面に、レイが最初に当たる距離（当たらない・始点が直方体の中にあるときは `maxDistance`）。RailCamera のめり込み防止に使う。壁は手前の面から `radius` だけ手前で止め、始点がそれより面に近いときは 0 にする（プレイヤーは壁の面から 0.25 まで近づけるため、箱の判定だと始点が中に入って当たらない扱いになる）。ゲートの柱・梁・遮断棒（今の高さ）も箱として調べ、余白は `radius` と 0.12（`kGateCameraMargin`。カメラの近平面 0.1 より少し大きい）の小さい方にする |
| `FindGateArea(position)` | どのゲートも開いていないときに、どのゲートの目印の上（中心から 0.6 以内、上面との高さの差 0.1 以内）に立っているか（いないときは -1。まだ開けられないゲートは除く） |
| `ClampBehindClosedGate(position)` | 閉じているゲートより先へ進めないよう押し戻した座標を返す |
| `GetSpawnPosition()` | プレイヤーの開始位置（上面の真ん中） |

### InkEffectManager（`objects/InkEffectManager.h/.cpp`）

インクのしぶき・的の破片・撃破時の閃光の演出。起動時にしぶき 160・破片 48・閃光 8 個の Obj3D を生成して使い回し、空きが無いときは一番古いものを上書きする。

| 種類 | モデル | 動き |
| --- | --- | --- |
| しぶき | `Sphere/sphere.obj`（インクの黄色） | 重力 12 で落ち、飛ぶ向きへ伸びる（最大 3 倍）。寿命の後半で縮んで消える。大きさは撃ったとき 0.02〜0.04、レール走行中 0.025〜0.05、出発の合図 0.035〜0.065 |
| 破片 | `InkShard/shard.obj`（的の緑・オレンジ・白・黒） | 重力 14 で落ちながら回転する。寿命の後半で縮んで消える |
| 閃光 | `Sphere/sphere.obj`（白・ライティングなし） | 0.12 秒で 4 倍に広がりながら透明になる |

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*)` | モデルの読み込みと、使い回す Obj3D の生成 |
| `Reset()` | 出ている演出をすべて消す |
| `EmitTargetBreak(position)` | 的を壊したときの演出（破片 10・しぶき 14・閃光 1） |
| `EmitInkSplash(position, direction, count)` | 指定した向きへ飛び散るしぶき（弾を撃ったときの手元に使う） |
| `EmitRailTrail(position, backward)` | レールを進んでいる間、足元から後ろへ飛ぶしぶき（1 回で 1 粒） |
| `EmitLaunchBurst(position, count)` | 出発の合図に、しぶきを高く打ち上げる（落ちたところにインクの跡が残る） |
| `EmitDefeatBurst(position)` | やられ演出で、自機が敵のインク（ピンク）になって全方向へ弾け飛ぶしぶき（48 粒）と閃光。しぶきは何かに着いても塗らない |
| `EmitGoalBreak(position)` | ゴールの的を壊したときの演出。普通の的と同じ作りで、破片 24（大きさ 0.2〜0.4）・しぶき 40（大きさ 0.1〜0.2）・閃光 1（大きさ 0.6）にし、速く遠くまで長く飛ばす |
| `EmitEnemyBreak(position)` | 雑魚敵を倒したときの演出。破片 16（敵の赤・暗い灰色・白、大きさ 0.1〜0.2）・敵のインク（ピンク）のしぶき 24（大きさ 0.07〜0.14。何かに着いても塗らない）・閃光 1（大きさ 0.4） |
| `EmitRailUnlockStreak(from, to)` | 鍵の的からレールの管が伸び始める位置へ飛ぶ光の粒 20 個（ボスの予備動作と同じ種類、鍵の的の輪と同じ水色）。着くまでの時間を 0.25〜0.6 秒で粒ごとにずらし、寿命が尽きる瞬間にちょうど着く速さで飛ばして、的からレールへ光が流れる筋に見せる |
| `SetLandingHandler(handler)` | しぶきが面に着いたかを調べてインクを塗る処理を渡す（塗る半径はしぶきの大きさの 6 倍） |
| `Update(deltaTime)` / `Draw()` | 移動・回転・縮小・寿命の更新 / 描画 |

### ComboCounter（`objects/ComboCounter.h/.cpp`）

的を続けて壊したときの連鎖数。壊すたびに 1 増え、2 秒以内に次の的を壊さないと 0 に戻る。先に進む条件にはしない。

| 関数 | 内容 |
| --- | --- |
| `Reset()` | 連鎖数・最大連鎖数を 0 に戻す |
| `RestoreMaxCombo(maxCombo)` | 最大連鎖数だけを、覚えておいた値に戻す（チェックポイントからやり直すとき） |
| `AddHit()` | 連鎖数を 1 増やし、途切れるまでの時間を最初からにする |
| `Update(deltaTime)` | 途切れるまでの時間と、増えたときに弾む表示の時間（0.15 秒）を進める |
| `GetCombo` / `GetMaxCombo` / `GetRemainingRate` / `GetPopRate` | 今の連鎖数 / 最大連鎖数 / 途切れるまでの残りの割合 / 弾む表示の残りの割合 |

### StageInfo（`objects/StageInfo.h`）

ステージの数・番号・名前と、ステージごとのデータのフォルダ（ヘッダーオンリー）。スタート台の正面の辺がステージ1、右がステージ2、左がステージ3、後ろが最後のステージ（ステージ1〜3をすべてクリアすると出られる）。

| 項目 | 内容 |
| --- | --- |
| `kStageCount` / `kFinalStageIndex` / `kMidBossStageIndex` | ステージの数（4）/ 最後のステージの番号（3）/ 中ボスのいるステージの番号（2。ステージ3） |
| `GetStageDirectory(stageIndex)` | `resource/stage/stage1/` などのフォルダ |
| `GetStageLabel(stageIndex)` | エディターの一覧に出す名前（`Stage 1 (Front)` など） |
| `ToStageNumber(stageIndex)` / `IsValidStageIndex(stageIndex)` | 画面に出す 1 始まりの番号 / 範囲内か |

### StageProgress（`objects/StageProgress.h`）

ステージの進み具合（ヘッダーオンリー）。`GameContext` に入れてシーンをまたいで残す。

| 項目 | 内容 |
| --- | --- |
| `currentStageIndex` | 今編集・プレイしているステージ（0 始まり） |
| `clearedStages` / `Reset()` | ステージごとにクリアしたか / クリアしたステージを忘れる |
| `IsFinalStageUnlocked()` / `IsStageSelectable(stageIndex)` | 最後のステージに出られるか / そのステージのゲートを開けられるか |
| `isPlaySessionMode` / `IsClosedForPlaySession(stageIndex)` | プレイ会用の設定か（GameScene が調整項目 `playSessionMode` を毎フレーム書き込む）/ プレイ会用の設定で閉じているステージか（最後のステージだけ）。クリアしたときの流れは、設定していないときと同じ |

### StageResult（`objects/StageResult.h`）

クリア画面へ渡すプレイの結果（壊した的の数・的の総数・最大連鎖数）。シーンは切り替えのたびに作り直されるため、`GameContext` に入れてシーンをまたいで残し、GameScene がクリア直前（ボスを倒して CLEAR へ移る直前）に書き込み、ClearScene が読み出す。最後のステージには的を置いていないため、今は的の数は 0 になる。

---

## 6. Camera（カメラ）

### RailCamera（`Camera/RailCamera.h/.cpp`）

レール追従カメラ（三人称視点のプレイ用カメラ）。計算した位置・向きをカメラ `"default"` に反映する。

| 項目 | 内容 |
| --- | --- |
| 位置 | プレイヤーの基準位置から `cameraHeightOffset` だけ上の点を中心に、カメラの向きの後ろ側へ `cameraDistance` だけ離した位置。照準を動かすとプレイヤーの周りを回り込む |
| めり込み防止 | 回転の中心からカメラへのレイが地面（地面の高さより下へ向かうときだけ）かスタート台（`StartPlatform::Raycast()`）に当たるときは、面から 0.3（`kCollisionRadius`）手前までカメラを寄せる。ほかの物は調べない |
| 向き | 基準向きへ `cameraFollowSharpness` で少し遅れて追従させた向き＋マウスの照準オフセット。リセット直後は遅れなしで合わせる |
| 照準 | マウス移動量 × `mouseSensitivity`。左右は制限せず 360° 振り向ける。上下は `aimPitchLimit` の範囲に制限する |

| 関数 | 内容 |
| --- | --- |
| `Initialize(paramGroup)` | 調整項目（`cameraHeightOffset` / `cameraDistance` / `cameraFollowSharpness` / `mouseSensitivity` / `aimPitchLimit`）の登録 |
| `Reset()` | 照準オフセットを 0 に戻し、次の更新で追従の遅れなしにレールの向きへ合わせる |
| `TurnAimToward(basePosition, baseRotation, target)` | 照準を指定した点へ向ける（上下は可動範囲に収める）。照準オフセットを変えた分を追従中の向きから引くため、見えている向きはその瞬間には変わらず、その後の更新でなめらかに回る。ボスの輪に乗った瞬間に、ボスを画面の中央へ入れるのに使う |
| `RebaseFollowRotation(newBaseRotation)` | 追従する基準の向きを付け替え、見えている向きが変わらないよう左右の照準オフセットに差を足す。出発ゲートを開け始めた瞬間に、選んだステージのレールの始点の向きへ付け替える（付け替えないと、台の上で振り向いた分だけレールに乗った後もレールの正面からずれる） |
| `Update(basePosition, baseRotation, isInputEnabled, input, deltaTime, groundHeight, startPlatform)` | 位置・向き・前方ベクトル・右方向ベクトルを計算し、カメラに反映する。`groundHeight` と `startPlatform`（nullptr なら調べない）はめり込み防止に使う |
| `GetPosition` / `GetRotation` / `GetForward` / `GetRight` | 計算結果の取得 |

### ScreenImpact（`Camera/ScreenImpact.h/.cpp`）

衝撃の瞬間のヒットストップと画面の揺れ。GameScene が持ち、出発ゲート・出発の演出から使う。

| 関数 | 内容 |
| --- | --- |
| `Trigger(hitStopDuration, shakeAmplitude, shakeDuration)` | ヒットストップと揺れを始める（前の衝撃は上書きする） |
| `TriggerIfStronger(hitStopDuration, shakeAmplitude, shakeDuration)` | 今の揺れ（残り時間で弱めた幅）より強いときだけ揺れを起こし直す。ヒットストップは長い方を残す（雑魚敵を倒した・プレイヤーが被弾した瞬間の小さな衝撃に使い、続いている大きな揺れを打ち消さない） |
| `Update(float)` / `Reset()` | 進める / 止める |
| `IsHitStopping()` / `IsShaking()` | ヒットストップ中か / 揺れている最中か |
| `GetShakeOffset(right, up)` | カメラに足す揺れのずれ（時間とともに弱まる） |

### CameraPose（`Camera/CameraPose.h`）

カメラの位置と向きの組と、演出のカメラワークで使う計算（`CameraPoseMath`）。

| 関数 | 内容 |
| --- | --- |
| `LookAt(position, target)` / `LookRotation(from, to)` | 注目する点へ向けたカメラ / その向き |
| `Lerp(from, to, t)` / `LerpAngle(from, to, t)` | 2 つの画を混ぜる（角度は近い回り方で補間する） |
| `WorldToScreenUv(position, viewProjection)` | ワールド座標を画面の UV に変換する（放射ブラーの中心に使う） |
| `IsInView(position, viewProjection)` | ワールド座標が画面に映っているか（カメラの後ろは映っていないとする。サブウェポンの狙う的を選ぶのに使う） |

- 放射ブラーは `Application::TriggerRadialBlur(center, width, duration)`（Engine）でかけ、時間とともに弱めて元の表示に戻す。

### DebugTopCamera（`Camera/DebugTopCamera.h/.cpp`）

レール全体を真上から見下ろす俯瞰デバッグカメラ（カメラ `"debug_top"`）。Edit モード中は常に有効で、Play に入るとプレイ用カメラに切り替わる。

| 関数 | 内容 |
| --- | --- |
| `Initialize(Obj3dCommon*)` | カメラを生成し、高さ 30 から真下を向かせる |
| `Enable()` / `Disable()` | 俯瞰カメラを ON / OFF にする。Edit に戻ったとき / Play に入ったときに GameScene が呼ぶ。位置と向きは OFF の間も残す |
| `SetPose(pose)` | カメラの位置と向きを指定した画に合わせる。Edit モードで始めたときに、Play の最初と同じプレイ用カメラの画を GameScene が渡す |
| `UpdateMove(input)` | 有効な間、WASD で平面移動、QE で高さを移動する（速度 10） |
| `FocusOnPoint(position)` | 俯瞰カメラを ON にし、今の向きのまま position の手前 8.0 の位置へ寄せる（Rail Editor の Focus 用） |
| `IsEnabled()` | 有効かどうかを取得する |

---

## 7. UI

### Reticle（`UI/Reticle.h/.cpp`）

画面中央固定のレティクル。外枠（`Reticle/reticleOutline.png`）と中心ドット（`Reticle/reticle.png`）の 2 枚構成で、どちらも 48 × 48。弾が当たった瞬間は、中心のまわりに「×」のヒットマーカー（`Reticle/hitMarker.png`、`tools/generate_hit_marker.py` で生成）を一番上に重ねて出す。

| ヒットマーカー | 大きさ | 出す時間 | 色 |
| --- | --- | --- | --- |
| 当てただけ | 56 × 56 | 0.2 秒 | 白 |
| 倒した | 72 × 72 | 0.4 秒 | 赤（1, 0.25, 0.2） |

- 出た瞬間は 1.5 倍の大きさで、経過時間の割合の2乗で元の大きさへ縮める。出す時間の 40% を過ぎたら薄くしていく。
- 倒したときのマーカーを出している間は、当てただけのマーカーで上書きしない。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | スプライトを生成し、画面中央に置く |
| `Update(deltaTime)` | 行列の更新と、ヒットマーカーを縮めて薄くしていく |
| `SetAiming(bool)` | 狙えているときは中心ドットを赤、それ以外は白にする。GameScene は、レティクルの線の上で狙えているもの（的・雑魚敵・ゴールの的・ボス・中ボス）のうち一番手前のもの（`FindNearestAimedDistance()`。弾を撃つ点の奥行きと同じ求め方）を選び、手元からその撃つ点までが弾の射程（`PlayerBulletManager::GetRange()`、10）以内のときだけ true を渡す。遠くのものに合わせただけでは赤くしない |
| `NotifyHit(isKill)` | 弾が当たったことを知らせ、ヒットマーカーを最初から出す（`isKill` が true なら倒したときのマーカー） |
| `Draw()` | スプライト共通の描画前処理を行ってから描画する |

### InkGauge（`UI/InkGauge.h/.cpp`）

インクタンクの残りのゲージ。レティクルの右横（中心から右へ 40）に縦長の帯（10 × 56）を出し、残りに合わせて下から伸ばす（白一色の `RailTube/white.png` に色を付ける）。レティクルと同じときに描く。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` / `Reset()` | スプライトの生成 / 点滅を止める |
| `NotifyShortage()` | インクが足りなくて撃てなかったときに呼ぶ。0.5 秒のあいだ、0.08 秒ごとに帯と下地を赤と元の色に切り替える。押しっぱなしで毎フレーム呼ばれても、点滅の進み方は最初に戻さず、残り時間だけを延ばす |
| `Update(rate, deltaTime)` / `Draw()` | 帯の長さと色の更新 / 描画 |

### StageHUD（`UI/StageHUD.h/.cpp`）

プレイ中の画面表示。ImGui を使わずスプライトで描くため、Release 構成でも表示される。Play 中のタイトル・カメラの回り込み以外で表示する。

| 表示 | 位置 | 内容 |
| --- | --- | --- |
| 残機 | 左上 | `UI/lifeIcon.png` を残機の最大値の数だけ並べ、減った分は暗く半透明にする。残機が減ったときは、失ったアイコンを 0.25 秒赤く左右に震わせてから、左右の半分（テクスチャの 32 × 64 ずつ）に割り、左右へ離しながら回して跳ね上げ、0.6 秒で落として薄くして消す（割れた後の場所は暗いアイコン）。やり直しの暗転中は待たせ、画面が見えるようになってから割る。一度に2つ減ったときは1つずつ割る。残機が増えたとき（やり直し）はすぐに合わせる |
| 壊した的の数 | 右上 | 下地（`UI/panel.png`）の上に標的のアイコンと「壊した数/総数」 |
| 連鎖数 | 壊した的の数の下 | オレンジの吹き出し（`UI/comboBubble.png`）に「+N」。増えた瞬間に弾み、途切れる直前に薄くなる |

- 数字は `UI/digits.png`（0〜9, +, / を 64 × 80 で横一列に並べたもの）から 1 文字ずつ切り出して並べる。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Update(lives, maxLives, destroyedCount, totalCount, combo, canPlayLifeLoss, deltaTime)` | 表示内容の更新。`canPlayLifeLoss` が false の間は残機のアイコンを割り始めない（GameScene は暗転中でないかを渡す） |
| `Draw()` | スプライト共通の描画前処理を行ってから描画する |

### KeyTargetMarker（`UI/KeyTargetMarker.h/.cpp`）

鍵の的に気づいてもらうために、鍵の的の上に出す「▼」の目印（`UI/keyTargetArrow.png`、`tools/generate_key_target_arrow.py` で生成）。GameScene は、レールを進んでいる間に生きている鍵の的が 35 以内にあり（`TargetManager::FindNearestKeyTarget()`）、今回のプレイでまだ鍵の的を壊していないときに出す（最初の鍵の的だけに出す）。

- 的の中心から 1.2 上の点を画面上の位置に直し、画面の端から 48 ピクセルより内側なら、そこで 10 ピクセル跳ねさせる（56 × 56）。外側なら画面の端に寄せ、三角の先を的のある向きへ回す。カメラの後ろにあるときは出さない。
- 出すときは 0.15 秒で濃くし、消すときは 0.25 秒で薄くする。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` / `Reset()` | テクスチャの読み込みとスプライトの生成 / 消した状態に戻す |
| `Update(isShown, targetPosition, cameraPosition, cameraForward, viewProjection, deltaTime)` | 出すかどうかと的の位置から、目印の位置・向き・濃さを決める |
| `Draw()` | 描画 |

### RailSwitchPrompt（`UI/RailSwitchPrompt.h/.cpp`）

鍵の的を壊して出たレールへ飛び移れるときに、そのレールがある側の画面の端に出す「A + SPACE」「D + SPACE」の案内（`UI/railSwitchLeft.png`・`railSwitchRight.png`。`tools/generate_rail_switch_prompt.py` で生成）。どちらのキーを押せばよいかを考えずに済むよう、レールがある側に、その向きのキーだけを出す。

- 左は画面の幅の 20%、右は 80% の位置、高さ 55% に 432 × 168 で出す。0.6〜1 の濃さで点滅させ、飛び移る向きへ 10 ピクセル揺らす。出すときは 0.12 秒で濃くし、消すときは 0.25 秒で薄くする。
- GameScene は、飛び移れる状態で（`Player::CanSwitchRail()`。足がレールに着いているか、跳ねている途中）、飛び移れる並走レールがあり（`Player::FindSideRailDirection()`。距離 8.0・高さの差 3.0 以内で真横。飛び移る処理と同じ条件）、それが鍵の的で出るレール（`TargetManager::IsKeyRail()`）で、今回のプレイでまだ乗っていない（`riddenRails_`）ときに、その側を渡す。乗ったレールの記録は、やり直しとステージの切り替えで消す。
- 最初にこの案内を出したときだけ、GameScene がゲームをゆっくりにする（`UpdateRailSwitchSlow()`）。レールを進む・飛び移り・敵・弾・ゴールの的・連鎖数・しぶきに渡す経過時間を 0.25 倍にし（`worldDeltaTime`）、カメラ（照準）とキーの入力は通常の速さのままにする。飛び移る（案内が消える）か、飛び移れなくなるか、実際の時間で 3 秒たったら戻す。速さは指数的に切り替える（`kRailSwitchSlowSharpness` 12）。タイトルから始め直すまで、もう一度はしない。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` / `Reset()` | テクスチャの読み込みとスプライトの生成 / 消した状態に戻す |
| `Update(side, deltaTime)` | 飛び移れる側（右 1、左 -1、無い 0）に合わせて、案内を出す・消す |
| `Draw()` | 描画 |

### TutorialHints（`UI/TutorialHints.h/.cpp`）

場面ごとに画面の上（高さ 13%、720 × 72）に1つずつ出す操作の案内（仮）。画像は `tools/generate_tutorial_hints.py` で生成する（`UI/hintMove.png`・`hintShoot.png`・`hintGate.png`・`hintRailShoot.png`）。

| 段階 | 出す場面 | 消える条件 |
| --- | --- | --- |
| Move「WASD で移動 / マウスで見回す」 | スタート台の上を動ける間 | 出し始めた位置から水平に 2.0 歩く |
| Shoot「左クリックでインクを撃つ」 | 同上 | 案内を出している間に 5 発撃つ |
| Gate「ゲートの前の目印で SPACE を押して出発」 | 同上 | 出発ゲートを開け始める |
| RailShoot「的を左クリックで撃ちながら進もう」 | レールを進んでいる間 | 的を1つ壊すか、6 秒たつ |
| KeyTarget「鍵の的を壊すと となりにレールが出る!」 | レールを進んでいて、生きている鍵の的が 35 以内にある間 | 鍵の的を壊す |
| HomingShot「Q で近くの的へ3発まとめて撃てる!」（`hintHomingShot.png`） | レールを進んでいて、飛び移り方の案内（`RailSwitchPrompt`）を出していない間 | Q でサブウェポンを撃つか、6 秒たつ |

- 消えた案内は 0.3 秒で薄くなり、0.4 秒置いて次の案内が少し上から下りてきながら出る。
- 先の操作を先にしたとき（案内の前にゲートを開けた・レールに乗った）は、レールの案内まで飛ばす。サブウェポンを案内より先に撃っていたら、サブウェポンの案内は出さない。
- GameScene は Play に入ったとき（コンティニューを除く）と R キーのやり直しで `Reset()` を呼ぶ。落ちてやり直しても出し直さない。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Reset()` | 最初の案内から出し直す |
| `Update(situation, deltaTime)` | 台の上か・レールの上か・プレイヤーの位置・撃ったか・ゲートを開けたか・的を壊したか・サブウェポンを撃ったか・飛び移り方の案内を出しているか（`Situation`）から案内を進める |
| `Draw()` | 今の案内と、消えていく前の案内を描く |

### StageLockedNotice（`UI/StageLockedNotice.h/.cpp`）

プレイ会用の設定（`StageProgress::isPlaySessionMode`）のときに、閉じている右・左のゲート（ステージ2・3）の前（ゲートの幅の中で、ゲートから手前へ 1.5 以内。`StartPlatform::IsInFrontOfPlaySessionClosedGate()`）に来たら出す「いまは遊べないよ!!」の画像（`UI/stageLocked.png`、`tools/generate_stage_locked_notice.py` で生成）。来た瞬間に 1.4 倍から 0.25 秒で弾むように縮んで出し（`EaseOutBack`）、離れたら 0.25 秒で薄くなって消える。画面の上から 3 割の高さに、832 × 260 で出す。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Update(isShown, deltaTime)` | 出すかどうかに合わせて、弾む動き・濃さを進める |
| `Reset()` / `Draw()` | 消した状態に戻す / 描画 |

### StageClearUI（`UI/StageClearUI.h/.cpp`）

ゴールの的を壊して大ジャンプで跳び上がった瞬間に出す「STAGE CLEAR!」。スプライトで描くため、Release 構成でも表示される。Play 中のタイトル・カメラの回り込み以外で、HUD の手前に描く。
画像は `tools/generate_stage_clear_assets.py` で生成する（`resource/UI/stageClear.png`、1280 × 320。GO! と同じ黄色いインクの斜体の文字。仮素材）。

| 表示 | 位置・大きさ | 動き |
| --- | --- | --- |
| STAGE CLEAR! | 画面上から 38% の高さ、1000 × 250 | 3 倍から 0.2 秒で押しつけるように収まり、0.5 秒左右に揺れて止まる。1.6 秒表示した後、0.4 秒で上へ 60 抜けながら消える（全部で 2.7 秒。大ジャンプの 3 秒より短く、着地の前に消える） |

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Reset()` / `Begin()` | 何も表示していない状態に戻す / 出す |
| `Update(float)` / `Draw()` | 表示の動きを進める / 描画（表示していないときは何もしない） |

### BossHpGauge（`UI/BossHpGauge.h/.cpp`）

ボスの体力ゲージ。画面の上（高さ 4.5%）の中央に、幅 720 の横長のゲージを出す。白一色の画像（`resource/RailTube/white.png`）に色を付けて描くため、専用の画像は無い。スプライトで描くため、Release 構成でも表示される。

- 今の形態の体力を表す。色は形態ごとに変える（1形態目は黄色、2形態目は紫）。
- 減った分は、白い帯が少し遅れて縮んで追いつく。
- ゲージの下に形態の数だけ小さな印を並べ、今とこれからの形態をその形態の色で、使い切った形態を暗い色で出す。
- 形態が変わると、空の状態から満タンまで伸ばす。
- GameScene は、Play 中でプレイが始まっていて、ボスがまだ倒されていない間だけ出す。ステージ3の中ボスと戦っている間は、中ボスの体力を1形態目として出す（形態の印は2つ出たまま）。出すとき・消すときは濃さを少しずつ変える。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` / `Reset()` | テクスチャの読み込みとスプライトの生成 / 消した状態に戻す |
| `Update(isShown, hp, maxHp, phase, deltaTime)` | 出すかどうかと体力・形態から、帯の長さ・色・濃さを決める |
| `Draw()` | 描画（見えていないときは何もしない） |

### SpeedLines（`UI/SpeedLines.h/.cpp`）

画面の中心から外側へ流れる白いスピード線（`UI/speedLine.png`、28 本）。レールを進んでいる間だけ濃くなり、乗っていないときはゆっくり消える。画面の中心付近（半径 280 ピクセル）は自機と照準が見えるよう空けておく。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Reset()` | 線を置き直し、表示の濃さを 0 に戻す |
| `Update(isActive, deltaTime)` / `Draw()` | 線の移動と表示の濃さの更新 / 描画 |

### DamageInkEffect（`UI/DamageInkEffect.h/.cpp`）

プレイヤーの体力を、画面の縁から迫る敵のインクで表現する。描くのはポストプロセスの `DamageInk`（`Engine/Graphics/Shaders/PostProcess/DamageInk.PS.hlsl`）で、このクラスは体力の残りの割合から強さを求めて `Application::SetDamageEffect(amount, flash)` に渡す。HUD のアイコンは残機に使うため、体力は数字やアイコンでは出さない。

| 体力の残り | 見た目 |
| --- | --- |
| 満タン | 何もかけない |
| 減るほど | 画面の四隅からピンクのインクがにじみ、縁全体を囲んで内側へ迫る。景色の色も抜けていく |
| 35% 以下 | 鼓動のように脈打つ（1 秒に 1.2 回） |
| 被弾の瞬間（1 フレームで 5% 以上減ったとき） | 画面全体を一瞬ピンクに寄せ、0.4 秒で戻す。塗られた輪に乗っている間の、少しずつ減るダメージでは寄せない |

- 体力は自然回復で少しずつ戻るため、インクも時間とともに少しずつ引いていく。

- インクの広がりは体力の減り具合（0: 満タン 〜 1: 尽きた）へ少しずつ寄せ、じわっと迫って見えるようにする。やり直しで体力が満タンに戻ると、インクが引いていく。
- インクの縁は 2 つの波で波打たせ、時間とともに動かす。縁のすぐ外側は暗いピンクにして、インクの盛り上がりに見せる。
- Play 中だけかける。Edit モードとシーンの終わり（`GameScene::Finalize()`）では外す。
- 放射ブラーなど、ほかのポストプロセスをかけている間はそちらを優先し、終わったら体力の表現に戻る（`Application::Draw()`）。

| 関数 | 内容 |
| --- | --- |
| `Reset()` | 表示を消し、ポストプロセスからも外す |
| `Update(hpRate, isVisible, deltaTime)` | 体力の残りの割合からインクの広がり・色づきを求め、ポストプロセスに渡す |

| 定数 | 値 | 内容 |
| --- | --- | --- |
| `DamageInkEffect.h::kFollowSpeed` | 6.0 | インクの広がりを体力から求めた広がりへ寄せる速さ（1 秒あたりに残りの差を詰める割合） |
| `DamageInkEffect.h::kFlashDuration` | 0.4 | 被弾した瞬間の色づきが消えるまでの時間（秒） |
| `DamageInkEffect.h::kDangerHpRate` | 0.35 | 体力の残りの割合がこれ以下で脈打たせる |
| `DamageInkEffect.h::kFlashMinDropRate` | 0.05 | 1 フレームでこれ以上減ったら、被弾した瞬間として画面を色づける |
| `DamageInkEffect.h::kPulseAmplitude` / `kPulseFrequency` | 0.08 / 1.2 | 脈打つときに広げる最大の量 / 1 秒あたりの回数 |
| `DamageInk.PS.hlsl::kInkStartRadius` / `kInkFullRadius` | 1.45 / 0.75 | 体力満タン / 尽きたときのインクの縁の位置（画面の中心から縁までを 1 とした距離。角は約 1.41） |
| `DamageInk.PS.hlsl::kMaxDesaturation` | 0.6 | 体力が尽きたときに景色の色をどこまで抜くか |
| `DamageInk.PS.hlsl::kFlashTintRate` | 0.35 | 被弾した瞬間に画面全体をインクの色へどこまで寄せるか |

### HelpOverlay（`UI/HelpOverlay.h/.cpp`）

H キーで開閉する操作説明。操作方法と画面の流れ（どうすれば各画面へ進むか）を 1 枚の画像（`UI/help.png`、1440 × 800）で画面中央に等倍表示し、後ろのゲーム画面を黒の半透明で暗くする。閉じている間は左下に「H あそびかた」の案内（`UI/helpHint.png`）を出す。プレイ会用の設定のときも同じ画像を出す（画面の流れをステージ3だけにした `UI/helpPlaySession.png` は、2026-11-24 から使っていない）。ImGui を使わずスプライトで描くため、Release 構成でも表示される。

- 画像は `tools/generate_help_texture.py` で生成する（Project フォルダで `python tools/generate_help_texture.py`、Pillow が必要）。操作やキーを変えたときは、スクリプトの `CONTROLS` / `FLOWS` を書き換えて実行し直す。
- GameScene では Play モード中だけ開ける（Edit モードで ImGui の文字入力に H を打っても開かないようにするため）。開いている間は `Update()` の冒頭で戻り、ゲームの進行と入力をすべて止める。
- GameOverScene でも開ける。開いている間は SPACE でタイトルへ戻らない（ClearScene では結果の表示の邪魔になるため出さない）。

| 関数 | 内容 |
| --- | --- |
| `Initialize(SpriteCommon*)` | テクスチャの読み込みとスプライトの生成 |
| `Update(input, isEnabled)` | H キーで開閉する。`isEnabled` が false の間は閉じて、案内も出さない |
| `IsOpen()` | 説明を開いているか |
| `Draw()` | スプライト共通の描画前処理を行ってから描画する |

---

## 8. Editor（配置エディター）

3 つとも Edit モード中だけ動く。Play モード中は `Update()` の冒頭で何もせずに戻る。

#### ステージごとのデータ

- 3 つとも、全ステージ（`StageInfo::kStageCount` = 4）のデータを読み込んで持つ。編集・プレイしているステージのデータだけを今までどおりの配列（`rails_` / `targets_` / `enemies_`）に置き、ほかのステージの分は預けておく配列（`storedStageRails_` など）に入れる。`SetStageIndex()` で中身を入れ替えるので、ほかの処理は今のステージのデータだけを見ればよい。
- 編集履歴・未保存の判定・`unsavedStash_` は全ステージ分をまとめて持つ。Save / Load も全ステージまとめて行う。Ctrl+Z で、ほかのステージで行った編集も戻る。
- ステージは Rail Editor の一番上で選ぶ。選ぶと `RailEditor::ConsumeStageChangeRequest()` で GameScene に伝わり、`GameScene::SwitchStage()` が 3 つのエディター（TargetManager・EnemyManager 経由）を同じステージに切り替える。
- 起動時・シーンの作り直し時は、`StageProgress::currentStageIndex`（シーンをまたいで残る。GameScene が `Initialize()` の引数で渡す）のステージから始める。

### RailEditor（`Editor/RailEditor.h`、`Editor/RailEditor*.cpp`）

レールのデータを持ち、編集もできる。GameScene はこのクラスからレール上の位置・向きを受け取る。

| ファイル | 内容 |
| --- | --- |
| `RailEditor.cpp` | 編集の操作。初期化とパネルの UI（`Initialize()` / `Update()`）・制御点やレールの追加（`InsertControlPoint()` / `GenerateSpiral()` / `AddRail()` など）・ステージやレールの選択（`SetStageIndex()` / `SwitchActiveRail()` / `SelectPoint()` など）・Scene ビューでのドラッグ（`UpdateMouseDrag()`） |
| `RailEditorDraw.cpp` | 見た目。描画（`Draw()`）・Edit 中の曲線の管（`UpdateEditTubes()` / `AppendTubeMesh()`）・Play 中のレール本体の管（`BuildTubes()` / `DrawTubes()`）・通った区間の塗り（`PaintActiveRail()` / `ClearPaint()`）・鍵のレールの出し入れ（`UpdateRailLocks()` / `ResetRailLocks()` / `ResetStageRailLocks()`） |
| `RailEditorCurve.cpp` | 曲線の計算。レール上の位置・向き・速さ（`GetPositionOnRail()` / `GetRotationOnRail()` / `GetForwardOnRail()` / `GetSpeedOnRail()` / `AdvanceTByDistance()`）・一番近いレール（`ComputeNearestTOnRail()` / `FindNearestRail()`）・制御点やチェックポイントの問い合わせ（`GetTOfControlPoint()` / `FindPassedCheckpoint()` など）・統計（`ComputeActiveRailStats()`） |
| `RailEditorData.cpp` | 保存・読み込み（`SaveToJson()` / `LoadFromJson()` / `LoadRailsFromFiles()` と `rail*.json` の読み書き）・編集履歴（`MakeSnapshot()` / `ApplySnapshot()` / `CommitEditIfChanged()` / `UndoEdit()` / `RedoEdit()`） |
| `RailEditorInternal.h` | 上の 4 つのファイルで共通して使う定数 |

#### レールの仕組み

- レールはステージごとに複数本持てる。ゲームで使うのは、今のステージの「アクティブなレール」1 本。
- 1 本のレールは制御点（ControlPoint）の配列で、各制御点は次の値を持つ。
  - `position`：座標
  - `rotation`：Z だけをロール（バンク）として使う
  - `speed`：その区間の速度倍率
  - 分岐設定：保存はされるが、今の実行時には読まれない
  - `isCheckpoint`：チェックポイントにするか（通った後に落ちたら、この制御点の位置からやり直す）。延長・螺旋で作った制御点には引き継がない
- レールごとに、ゴールのレールか（`isGoalRail`）・ループするレールか（`isLoop`）・終点で自動で飛び移る先のレール（`endTransferRailIndex`。-1 は飛び移らない）を持つ。
- ループするレール（制御点 3 つ以上）は、最後の制御点から最初の制御点へつながり、すべての制御点を曲線が通る。曲線の計算には、「最後の制御点・すべての制御点・最初の制御点・2番目の制御点」の順に並べた別の配列（`loopCurvePoints`）を使う。こうすると、ループしないレールと同じ計算のまま 1 周する曲線になり、位置・向き・ロール・速さがつなぎ目で途切れない。この配列は読み込み・Undo・Edit 中の毎フレームの最後に作り直す（`RefreshLoopCurvePoints()`）。
  - 進行度 0 と 1 は同じ位置になる。プレイヤーの進行度は 1 を越えたら 0 へ回す。制御点 i を通る位置の進行度は i / 制御点数。
  - 始点・終点の目印は出さない。塗った区間は「塗り始めの進行度」と「そこから続いた終わりの進行度（1 を越えうる）」で持ち、つなぎ目をまたいで塗れる。1 周したら全体を塗った状態にする。
- 位置は Catmull-Rom スプラインで補間する。
- 向き（ピッチ・ヨー）は進行方向から逆算し、ロールは制御点間を線形補間する。ロールと速度は位置と同じ区間分けで補間し、制御点に設定した値がその制御点を通る位置で効く。
- Edit モードの描画では、アクティブなレールを黄色、それ以外を黒で表示する。
- Play モードの描画では、編集用の目印（曲線の点列・着地範囲、始点と終点以外の制御点の目印）は出さず、レール本体を管（半径 0.05）で描く。スタート台の上からどのステージのレールも見えるよう、今のステージ以外のレールも描く（乗れるのは今のステージのレールだけ）。今のステージ以外のレールの出方は、GameScene がそのステージの鍵の的から求めて `ResetStageRailLocks()` で渡す（鍵の的が残っているレールは点線）。
  - 管はレール 1 本につき 1 つのモデルで、Play に入った最初の描画で `BuildTubes()` が頂点から作る。Catmull-Rom の 1 区間を 24 に分け、区間の境目ごとに 8 角形の輪を置いて隣どうしを三角形でつなぐ。輪の横向きは前の輪から引き継ぎ、螺旋でも管がねじれないようにする。前回作ったときから制御点が変わっていないレールは作り直さない。
  - インクで塗った区間（`PaintActiveRail(t)` で広げ、`ClearPaint()` で消す）は黄色、それ以外はピンクにする。同じモデルを色違いの 2 つの Obj3D で共有し、`Obj3D::SetDrawIndexRange()` でそれぞれの区間のインデックスだけを描く。描画命令はレール 1 本につき最大 3 回（塗っていない区間・塗った区間・塗っていない区間）。
  - レールの始点と終点には制御点の目印を出す（今乗っているレールは黄色、それ以外は黒）。
  - 鍵の的が残っていて出ていないレールは、白い点線で描き、始点と終点の目印も出さない。点線は管と同じ頂点のうち、8 区間ごとに先頭 4 区間の三角形だけを詰めた別のモデル（`dashedTubeModel`）で、1 回の描画で済む。鍵の的をすべて壊したら、0.8 秒かけて始点から終点へ管を伸ばす（`EaseOutCubic`）。伸びていない区間は点線のまま描く。
  - 出ていないレールは `FindNearestRail()` の探索から外し、着地も並走レールへの乗り換えもできない。管を伸ばしている途中から乗れる。
- Edit 中の曲線は細い管（半径 0.04）、着地できる範囲はレールの左右に離した 2 本の管（半径 0.06）で描く。どちらもレール 1 本につき 1 つのモデル（`curveModel`・`landingRangeModel`）で、描画命令はそれぞれ 1 回。Catmull-Rom の 1 区間を 20 に分けて輪を置き、作り方は Play 中の管と同じ（`AppendTubeMesh()`）。
  - `UpdateEditTubes()` が、制御点か着地範囲の距離が前回から変わったときだけ作り直す。制御点の数が同じなら頂点の数も同じなので、頂点バッファを書き換えるだけにする（ドラッグ中に毎フレーム GPU のバッファを作り直さない）。

#### ImGui パネル「Rail Editor」

| 操作 | 内容 |
| --- | --- |
| Stage | 編集・プレイするステージを選ぶ（的・敵のエディターも同じステージに切り替わる）。以下の操作は選んだステージのレールに対して行う |
| レール一覧 | クリックでアクティブなレールを切り替える。ゴールのレールには (Goal) と出す |
| Goal Rail | アクティブなレールをゴールのレールにする（終点で止まり、乗るとゴールの的が現れる。`rail*.json` の `isGoalRail`）|
| Loop Rail | アクティブなレールをループするレールにする（`rail*.json` の `isLoop`）。一覧に (Loop) と出す |
| End Transfer Rail | 終点に着いたら自動で飛び移る先のレールの番号（-1 で飛び移らない。`rail*.json` の `endTransferRailIndex`）。飛び移る先のレールの、終点に一番近い位置へ乗る |
| New Rail | レールを 1 本追加し、アクティブにする |
| Add Control Point | アクティブなレールの末尾に、末尾 2 点と同じ向き・間隔で伸ばした位置へ制御点を追加し、選択する |
| Save / Load | 全ステージの全レールを JSON に保存する / JSON から読み込む |
| Show Control Point Models / Show Rail Curve | 制御点の目印（`RailMarker/railMarker.obj`、上下に尖った宝石の形） / 曲線の表示切り替え |
| Show Landing Range | 着地できる範囲（レールの左右、緑の点列）の表示切り替え |
| Drag Points In Scene / Keep Height | ON の間、Scene ビュー上で制御点を左ドラッグして動かせる（初期は OFF。レイから 0.5 以内の制御点を全レールから探し、別のレールの点ならそのレールをアクティブにする）。Keep Height が ON（初期値）なら水平な面の上で動かし高さを変えない。OFF なら画面に平行な面の上で動かす。目印を隠しているレールの制御点は掴まない |
| Length / Time | アクティブなレールの全長と、走り切るまでの秒数の目安（制御点の Speed × 調整項目 railSpeed で走ったとき。発射直後の加速・空中で遅くなる分は含まない） |
| 制御点一覧 | クリックで選択し、Position / Rotation / Speed / 分岐設定 / Checkpoint を編集する。チェックポイントの制御点は一覧に (Checkpoint) と出し、目印を緑で描く。Reset で初期値に戻す。Delete で削除する（最後の 1 点は削除できない）。Insert After で次の制御点との中間に制御点を挿入する（末尾なら延長）。Focus またはダブルクリックで、俯瞰カメラをその制御点へ寄せる。From Start に始点からその制御点までの長さと秒数を出す。一覧は高さ 150 の枠の中だけでスクロールする。選択中の制御点の目印は水色で、他の制御点より大きく（0.2 → 0.35）描く |
| Spiral | 選択中の制御点の後ろに、その点から始まる螺旋（らせん階段のような形）の制御点をまとめて挿入する。Radius（半径。下限 1）/ Rise / Turn（1 周で上がる高さ。負なら下がる）/ Turns（周回数。下限 0.25）/ Points / Turn（1 周の制御点数 4〜32）/ Right・Left（回る向き）で形を決める。前の制御点から進んできた向きのまま螺旋に入るよう、円の中心を進む向きの横に置く。末尾に足すときは、螺旋の終わりまで曲線が通るよう向きを決めるだけの点を 1 つ多く足す。後ろの制御点は消さずに残す。作った後は螺旋の終わりの点を選ぶ。Ctrl+Z で戻せる |
| 未保存の表示 | 保存していない変更があるとき、Save の下に「未保存」と出す（TargetEditor・EnemyEditor も同じ） |

#### 主な関数（GameScene から使うもの）

| 関数 | 内容 |
| --- | --- |
| `GetPositionOnRail(t)` | 進行度 t の座標 |
| `GetRotationOnRail(t)` | 進行度 t の向き（ピッチ・ヨー・ロール） |
| `GetForwardOnRail(t)` | 進行度 t の進行方向（正規化済み） |
| `GetSpeedOnRail(t)` | 進行度 t の速度倍率（制御点の Speed を補間したもの） |
| `FindNearestRail(worldPos)` | 全レールから最も近いレール・進行度・距離・最近傍点を求める。粗いサンプリング 200 点のあと、三分探索で 20 回絞り込む |
| `SwitchActiveRail(index)` | アクティブなレールを切り替える |
| `IsGoalRail(railIndex)` | 今のステージのそのレールがゴールのレールか |
| `IsLoopRail(railIndex)` | 今のステージのそのレールがループするレールか（制御点が足りず輪にならないレールは false） |
| `IsOnOppositeRoute(worldPos)` | 指定した位置が、分かれ道の反対側の道にあるか。終点で自動で飛び移る先が同じレールどうしを分かれ道の組とみなし、アクティブなレールより反対側のレールに近ければ true（サブウェポンの狙う的を選ぶのに使う） |
| `FindEndTransfer(railIndex, outRailIndex, outT)` | そのレールに終点で飛び移る先が決めてあれば、そのレールと乗る位置の進行度を返す（決めていない・出ていないレール・曲線を作れないレールなら false） |
| `SetRailTint(railIndex, color, rate)` / `ClearRailTints()` | 今のステージのレールの管の色を、指定した色へ `rate` だけ寄せて描く（ボスの輪の塗り返し用）/ 全レールの色を元に戻す |
| `SetStageIndex(stageIndex)` / `GetStageIndex()` / `ConsumeStageChangeRequest(outStageIndex)` | ステージを切り替える（0 番のレールをアクティブにする）/ 今のステージ / Stage の一覧で選び直されたステージを返す（1 回読むと消える） |
| `GetControlPointsCenter()` / `GetControlPointsRadius()` | 俯瞰カメラを自動で合わせるための、制御点全体の中心と半径 |
| `SetLandingRangeRadius(radius)` | 着地範囲の表示に使う許容距離を受け取る |
| `ToggleShowControlPointModels()` / `ToggleShowCurve()` | キー操作用の表示切り替え |
| `SaveToJson()` / `LoadFromJson()` | 保存・読み込み。起動時は自動で読み込む |
| `GetTOfControlPoint(index)` / `GetSelectedPointIndex()` / `SelectPoint(rail, point)` | 途中からの Play 用。制御点を通る位置の進行度（両端の制御点は曲線の始点・終点に丸める）/ 選択中の制御点 / Play から戻ったときの選び直し |
| `ResetStageRailLocks(stageIndex, lockedRails)` / `GetStageRailCount(stageIndex)` | 指定ステージのレールに出方をすぐ反映する（今のステージ以外のレールを描くため）/ 指定ステージのレールの本数 |
| `UpdateRailLocks(lockedRails, deltaTime)` / `ResetRailLocks(lockedRails)` | 出ていないレールを反映し、出たレールの管を伸ばす / 管を伸ばす演出を飛ばしてすぐ反映する（リスタート・チェックポイント用） |
| `FindPassedCheckpoint(t)` | アクティブなレールで、進行度 t までに通ったチェックポイントのうち最も先の制御点を返す（無ければ -1）。途中に着地した場合も、手前のチェックポイントは通ったものとする |
| `ConsumeFocusRequest(outPos)` / `SetBaseRailSpeed(speed)` | Focus の操作があれば選択中の制御点の位置を返す / 走り切るまでの秒数の計算に使う railSpeed を受け取る |

### TargetEditor（`Editor/TargetEditor.h`、`Editor/TargetEditor*.cpp`）

的の配置データを持ち、Scene ビュー上で編集できる。

| ファイル | 内容 |
| --- | --- |
| `TargetEditor.cpp` | パネルの UI（`Initialize()` / `Update()` / `DrawSelectedTargetUI()` / `DrawTargetList()` / `UpdateShortcuts()`）・的の追加・複製・削除（`AddTargetInFrontOfCamera()` / `AddTargetAt()` / `DuplicateSelectedTarget()` / `DeleteSelectedTarget()`）・取得と設定（`GetTargetCount()` / `GetTargetPosition()` / `SetSelectedIndex()` など） |
| `TargetEditorPicking.cpp` | Scene ビューでのマウス操作。レイ（`ComputeGameViewportRect()` / `ComputeMouseRay()`）・掴む判定（`PickTargetIndex()`）・ドラッグ（`UpdateMouseDrag()` / `StartDrag()`）・スナップ（`ApplySnap()`）・選んでいないときのクリックの通知（`ReportScenePickWhileInactive()`） |
| `TargetEditorData.cpp` | 保存・読み込み（`SaveToJson()` / `LoadFromJson()` / `LoadTargetsFromFile()` / `GetSaveFilePath()`）・編集履歴（`MakeSnapshot()` / `ApplySnapshot()` / `CommitEditIfChanged()` / `UndoEdit()` / `RedoEdit()`）・ステージの切り替え（`SetStageIndex()` / `GetStageTargets()`） |

#### ImGui パネル「Target Editor」

| 操作 | 内容 |
| --- | --- |
| Placement Mode | ON の間だけ、マウスでのドラッグ移動を受け付ける |
| Keep Height | ON なら、ドラッグで高さを変えずに水平に動かす（初期は OFF） |
| Snap | ON なら、ドラッグで動かした座標を指定した間隔（初期値 0.5、下限 0.05）のグリッドに合わせる |
| Add Target | カメラの前方 15.0 の位置に的を追加し、選択する |
| Duplicate（Ctrl+D） | 選択中の的を、カメラの右方向へ 1.5 ずらして複製する |
| Delete Target（Delete キー） | 選択中の的を削除する |
| Save / Load | 全ステージの `resource/stage/stageN/target.json` への保存・読み込み |
| 選択中の的 | Position（座標）・Unlock Rail（壊すと出るレール）・Alive（生存フラグ。TargetManager が足す）を編集する |
| 的の一覧 | 高さ 100 の枠の中でスクロールする。クリックで選択、ダブルクリックで Focus |
| F キー | 選択中の的へ俯瞰カメラを寄せる（Focus） |
| マウスドラッグ | Scene ビュー上で的を左ドラッグして動かす。レイから 1.0 以内の的を掴み、画面に平行な面の上で動かす。Shift を押しながら掴むと高さだけを動かす。何も無い所をクリックすると選択を外す |

- 的ごとに、壊すと出るレール（`unlockRailIndex`、-1 は鍵の的ではない）を持つ。JSON に保存する（無い古いデータは -1 として読む）。
- Editors で Target Editor を選んでいない間は、パネルを出さず、ドラッグ・ショートカットも受け付けない。そのときに Scene ビューで的をクリックすると Target Editor に切り替わり、その的を選ぶ（押したままならそのまま掴める）。
- 起動時に保存データを自動で読み込む。

### EnemyEditor（`Editor/EnemyEditor.h/.cpp`）

敵の配置データを持ち、Scene ビュー上で編集できる。操作感は TargetEditor と同じ。

#### 1 体分のデータ（EnemyPoint）

| 項目 | 内容 |
| --- | --- |
| `position` | 往復移動の中心座標 |
| `patrolDirection` | 往復する方向。長さがほぼ 0 になったら (1, 0, 0) に戻す |
| `maxHp` | 体力の最大値。初期値 3、下限 1 |

#### ImGui パネル「Enemy Editor」

| 操作 | 内容 |
| --- | --- |
| Placement Mode | ON の間だけ、マウスでのドラッグ移動を受け付ける |
| Add Enemy | カメラの前方 15.0 の位置に敵を追加し、選択する |
| Delete Enemy | 選択中の敵を削除する |
| Save / Load | 全ステージの `resource/stage/stageN/enemy.json` への保存・読み込み |
| 敵一覧 | クリックで選択する |
| 選択中の敵 | Position / Patrol Dir / Max HP をボタン UI で編集する |
| マウスドラッグ | 掴める距離・動かし方は TargetEditor と同じ（Keep Height・Snap・Shift での高さだけの移動は無い） |

- 古い保存データに `patrolDirection` や `maxHp` が無くても、初期値で補って読み込める。
- Editors で選んでいないときの動き（Scene ビューで敵をクリックすると Enemy Editor に切り替わる）は TargetEditor と同じ。
- ステージ1には敵を置かない方針のため、今の `resource/stage/stage1/enemy.json` は空（敵 0 体）。

### EditHistory / EditorDocumentManager（`Editor/EditHistory.h`、`Editor/EditorDocumentManager.h`）

レール・的・敵のエディターの Undo / Redo と、保存していない変更の管理（ヘッダーオンリー）。

- 各エディターは `IEditorDocument`（`UndoEdit()` / `RedoEdit()` / `SaveToJson()` / `IsModified()` / `GetDocumentName()`）を実装し、初期化時に `EditorDocumentManager` に登録、破棄時に登録を外す。
- `EditHistory<T>` は確定した状態を履歴に積む（1 エディターあたり最大 100 件）。状態ごとに番号を振り、保存したときの番号と比べて未保存かどうかを判定する。Undo で保存したときの状態まで戻れば未保存の表示も消える。
- 各エディターは毎フレームの最後に、ImGui の操作中・ドラッグ中でなければ今の状態と最後に確定した状態を比べ、変わっていれば 1 回の編集として確定する。パネルの入力欄での編集もこれで拾う（的の生存フラグは配置データではないため履歴に積まない）。Load も 1 回の編集として積むため、Ctrl+Z で読み込む前に戻せる。
- `EditorDocumentManager` は「どのエディターを編集したか」の順番を覚え、Ctrl+Z ではレール・的・敵をまたいで編集した順に戻す。
- クリア・ゲームオーバーなどでシーンが切り替わると、エディターは作り直されてファイルから読み込み直す。保存していない変更が消えないよう、エディターは破棄されるときに未保存の内容を static な置き場（`unsavedStash_`）に取っておき、次に作ったエディターが読み込みの後で戻す。ファイルには書き込まず、戻した内容は「未保存」のまま（Ctrl+Z でファイルの状態に戻せる）。アプリを終了したときは取っておかない。

### EditorPicking（`Editor/EditorPicking.h`）

Scene ビュー上のマウス位置から画面奥へ伸びるレイを求める処理と、レイと平面の交点を求める処理（ヘッダーオンリー）。今は RailEditor が使う（TargetEditor・EnemyEditor は同じ処理をそれぞれのクラスに持っている）。

---

## 9. 保存ファイル一覧

| ファイル | 保存するクラス | 内容 | 反映のしかた |
| --- | --- | --- | --- |
| `resource/stage/stageN/rail/rail0.json`、`rail1.json` … | RailEditor | ステージごと・レールごとの制御点と、ゴールのレールか・ループするか・終点で飛び移る先のレール（N はステージの番号 1〜4） | 起動時に全ステージを自動で読み込む。以降は Save / Load ボタン（全ステージまとめて） |
| `resource/stage/stageN/target.json` | TargetEditor | ステージごとの的の座標・壊すと出るレール | 同上 |
| `resource/stage/stageN/enemy.json` | EnemyEditor | ステージごとの敵の座標・往復方向・最大 HP | 同上 |
| `resource/GlobalVariables/GameScene.json` | GlobalVariables（エンジン） | GameScene の調整項目（ゴールの的の体力・並走する距離・高さを含む） | 実行中の変更が自動で反映される |
| `resource/GlobalVariables/Boss.json` | GlobalVariables（エンジン） | ボスの調整項目（体力・攻撃・形態の変化） | 同上 |
| `resource/GlobalVariables/MidBoss.json` | GlobalVariables（エンジン） | ステージ3の中ボスの調整項目（体力・先を飛ぶ距離・高さ・攻撃） | 同上 |
| `resource/GlobalVariables/Title.json` | GlobalVariables（エンジン） | タイトルロゴの位置・大きさ・消え方、BGM・効果音の音量、ゲートを映す画の位置 | 同上 |

---

## 10. 操作キー一覧

### タイトル中（Play モード）

| キー | 内容 |
| --- | --- |
| SPACE | スタート（カメラの回り込みを始める） |
| ESC | ゲームを終了する（どの画面でも使える） |

### スタート台の上（Play モード）

| キー | 内容 |
| --- | --- |
| WASD | 台の上を動く |
| マウス移動 | 周りを見回す |
| 左クリック（押しっぱなしで連射） | 試し撃ち（的・敵には当たらず、台にインクを塗る） |
| SPACE | ジャンプ。出発ゲートの前の目印の上で押すと、ゲートが開く |

### プレイ中

| キー | 内容 |
| --- | --- |
| マウス移動 | 照準 |
| 左クリック（押しっぱなしで連射） | 射撃（インクを使う） |
| Q | サブウェポン（画面に映っている近くの的へ3発。インクを多く使う） |
| SPACE | レールに沿って進みながらその場で跳ねる |
| A / D ＋ SPACE | 押した方向の並走レールへ飛び移る |
| W / S ＋ SPACE | ループするレール（ボスの輪）の上で、カメラの前・後ろにある輪へ飛び移る |
| TAB | マウスカーソルの表示切り替え |

### デバッグ（モード問わず）

Release では F2・F4・F5 は効かず、R は `playSessionMode` が ON のときだけ効く。

| キー | 内容 |
| --- | --- |
| F2 | Edit / Play の切り替え |
| R | Play 中にタイトルから最初からやり直す（確認用の一時的な処理） |
| WASD / Q E | Edit 中の俯瞰カメラの平面移動 / 高さの移動 |
| F4 | 制御点の目印の表示切り替え |
| F5 | レール曲線の表示切り替え |
| Ctrl+Z / Ctrl+Y（Ctrl+Shift+Z） | Edit 中にレール・的・敵の編集を元に戻す / やり直す |
| Ctrl+S | Edit 中に、保存していない変更があるレール・的・敵をすべて保存する |

### クリア画面・ゲームオーバー画面

| キー | 内容 |
| --- | --- |
| SPACE | GAME へ戻る（タイトルから始まる） |
