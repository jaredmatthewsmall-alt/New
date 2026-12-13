// PulpitShow interface translations (English source -> 한국어 / 日本語).
// Interface text is translated by matching the English string; user content
// (slides, Bible text, song lyrics, anything typed) is never touched.
(function (root) {
  // [English, Korean, Japanese]
  const T = [
    // toolbar
    ['Bible', '성경', '聖書'], ['Media', '미디어', 'メディア'], ['Songs', '찬양', '賛美'], ['Text', '텍스트', 'テキスト'], ['Edit', '편집', '編集'],
    ['Theme', '테마', 'テーマ'], ['Show', '송출', '出力'], ['Live', '라이브', 'ライブ'], ['Stage', '무대', 'ステージ'], ['Screens', '화면', 'スクリーン'],
    ['Settings', '설정', '設定'],
    ['Bible (Ctrl+F)', '성경 (Ctrl+F)', '聖書 (Ctrl+F)'], ['Media bin', '미디어 보관함', 'メディアビン'], ['Song library', '찬양 목록', '賛美ライブラリ'],
    ['New text slides', '새 텍스트 슬라이드', '新しいテキストスライド'], ['Edit the open song or text', '열린 찬양이나 텍스트 편집', '開いている曲やテキストを編集'],
    ['Shape & Text editor (slide style)', '도형 및 텍스트 편집기 (슬라이드 스타일)', '図形とテキストのエディター（スライドのスタイル）'],
    ['Projector output on/off (F5)', '프로젝터 송출 켜기/끄기 (F5)', 'プロジェクター出力のオン/オフ (F5)'], ['Stage display on/off', '무대 화면 켜기/끄기', 'ステージディスプレイのオン/オフ'],
    ['Screen configuration', '화면 구성', 'スクリーン構成'],
    // remote control
    ['Remote', '리모컨', 'リモコン'], ['Control PulpitShow from a phone', '휴대폰으로 PulpitShow 조작', 'スマートフォンから PulpitShow を操作'],
    ['Remote control', '원격 조작', 'リモート操作'], ['Allow phones to control PulpitShow', '휴대폰에서 PulpitShow를 조작하도록 허용', 'スマートフォンからの PulpitShow の操作を許可'],
    ['Computer address', '컴퓨터 주소', 'コンピューターのアドレス'], ['PIN', 'PIN', 'PIN'], ['New PIN', '새 PIN', '新しい PIN'], ['Port', '포트', 'ポート'],
    ['Remote control is off.', '원격 조작이 꺼져 있습니다.', 'リモート操作はオフです。'], ['Starting…', '시작하는 중…', '開始しています…'],
    ['1 device connected', '기기 1대 연결됨', '1 台のデバイスが接続中'],
    ['This computer is not on a network.', '이 컴퓨터가 네트워크에 연결되어 있지 않습니다.', 'このコンピューターはネットワークに接続されていません。'],
    ['Choose a port from 1024 to 65535.', '1024에서 65535 사이의 포트를 선택하세요.', '1024～65535 のポートを選んでください。'],
    ['New PIN made. Connected phones need the new PIN.', '새 PIN을 만들었습니다. 연결된 휴대폰은 새 PIN이 필요합니다.', '新しい PIN を作成しました。接続中のスマートフォンには新しい PIN が必要です。'],
    ['Open the PulpitShow Remote app on an Android phone on the same Wi-Fi network. Tap Find, or type the address above, then enter the PIN. The first time, Windows may ask whether PulpitShow can use the network: allow it on private networks.',
      '같은 Wi-Fi에 연결된 Android 휴대폰에서 PulpitShow Remote 앱을 여세요. 찾기를 누르거나 위의 주소를 입력한 다음 PIN을 입력하세요. 처음에는 Windows에서 PulpitShow의 네트워크 사용을 허용할지 물을 수 있습니다. 개인 네트워크에서 허용하세요.',
      '同じ Wi-Fi に接続した Android スマートフォンで PulpitShow Remote アプリを開きます。「検索」をタップするか上のアドレスを入力し、PIN を入力してください。初回は Windows が PulpitShow のネットワーク使用を確認することがあります。プライベート ネットワークで許可してください。'],
    // left column
    ['Playlists', '재생목록', 'プレイリスト'], ['Open a saved playlist', '저장된 재생목록 열기', '保存したプレイリストを開く'],
    ['Save this playlist to a file', '이 재생목록을 파일로 저장', 'このプレイリストをファイルに保存'], ['New playlist', '새 재생목록', '新しいプレイリスト'],
    ['Add the open item to this playlist', '열린 항목을 이 재생목록에 추가', '開いている項目をこのプレイリストに追加'],
    ['New media folder', '새 미디어 폴더', '新しいメディアフォルダー'], ['Delete playlist', '재생목록 삭제', 'プレイリストを削除'],
    ['Remove from playlist', '재생목록에서 제거', 'プレイリストから削除'], ['Delete folder', '폴더 삭제', 'フォルダーを削除'],
    ['Song', '찬양', '曲'], ['Media', '미디어', 'メディア'],
    ['This playlist is empty.', '재생목록이 비어 있습니다.', 'このプレイリストは空です。'],
    ['Practice', '연습', '練習'], ['Service', '예배', '礼拝'], ['Backgrounds', '배경', '背景'], ['Announcements', '광고', 'お知らせ'], ['Countdowns', '카운트다운', 'カウントダウン'],
    ['New folder', '새 폴더', '新しいフォルダー'], ['Imported service', '가져온 예배', '読み込んだ礼拝'],
    // centre
    ['Open a playlist item, a Bible passage or a song', '재생목록 항목, 성경 본문 또는 찬양을 여세요', 'プレイリストの項目、聖書の箇所、または曲を開いてください'],
    ['Show verse numbers', '절 번호 표시', '節番号を表示'], ['Verse #', '절 번호', '節番号'], ['Verses per slide', '슬라이드당 절 수', 'スライドごとの節数'],
    ['1 verse / slide', '슬라이드당 1절', '1スライドに1節'], ['2 verses', '2절', '2節'], ['3 verses', '3절', '3節'], ['4 verses', '4절', '4節'],
    ['＋ Add to playlist', '＋ 재생목록에 추가', '＋ プレイリストに追加'], ['Size', '크기', 'サイズ'], ['Stage note', '무대 메모', 'ステージメモ'],
    // drawer
    ['Click media to show it ·', '미디어를 클릭하면 송출됩니다 ·', 'クリックで表示 ·'],
    ['What clicking media in this folder does', '이 폴더의 미디어를 클릭할 때 동작', 'このフォルダーのメディアをクリックしたときの動作'],
    ['Full screen (clears slide text)', '전체 화면 (슬라이드 텍스트 지움)', '全画面（スライドの文字を消す）'],
    ['Background (behind slide text)', '배경 (슬라이드 텍스트 뒤)', '背景（スライドの文字の後ろ）'],
    ['Loop videos', '동영상 반복', '動画をループ'], ['＋ Add files', '＋ 파일 추가', '＋ ファイルを追加'],
    ['Add to playlist', '재생목록에 추가', 'プレイリストに追加'], ['Remove from folder', '폴더에서 제거', 'フォルダーから削除'],
    ['Create a media folder on the left with ＋.', '왼쪽의 ＋로 미디어 폴더를 만드세요.', '左の＋でメディアフォルダーを作成してください。'],
    ['Translation', '번역본', '訳'], ['Import another translation (JSON)', '다른 번역본 가져오기 (JSON)', '別の訳を読み込む (JSON)'],
    ['John 3:16, ps 23, or search words…', '요 3:16, 시 23, 또는 단어 검색…', 'ヨハネ3:16、詩篇23、または語句を検索…'],
    ['Old Testament', '구약', '旧約聖書'], ['New Testament', '신약', '新約聖書'], ['◀ Books', '◀ 성경 목록', '◀ 書簡一覧'],
    ['Click a verse to show it · Shift-click for a range', '절을 클릭하면 송출 · Shift+클릭으로 범위 선택', '節をクリックで表示 · Shift+クリックで範囲'],
    ['＋ Add passage to playlist', '＋ 본문을 재생목록에 추가', '＋ 箇所をプレイリストに追加'],
    ['Add the selected passage to the playlist', '선택한 본문을 재생목록에 추가', '選択した箇所をプレイリストに追加'],
    ['Keep typing…', '계속 입력하세요…', '入力を続けてください…'],
    ['Click a result to open it, double-click to go live. Quotes = exact phrase.', '결과를 클릭하면 열리고, 두 번 클릭하면 송출됩니다. 따옴표 = 정확한 구절.', 'クリックで開き、ダブルクリックで表示します。引用符＝完全一致。'],
    ['Open', '열기', '開く'],
    ['Search song titles and lyrics…', '찬양 제목과 가사 검색…', '曲名や歌詞を検索…'], ['＋ New song', '＋ 새 찬양', '＋ 新しい曲'],
    // right column
    ['LIVE', '라이브', 'ライブ'], ['Previous (←)', '이전 (←)', '前へ (←)'], ['Next (→ / Space)', '다음 (→ / Space)', '次へ (→ / Space)'],
    ['Black', '검은 화면', 'ブラック'], ['Black screen (B)', '검은 화면 (B)', 'ブラック画面 (B)'], ['Logo', '로고', 'ロゴ'], ['Show logo (L)', '로고 표시 (L)', 'ロゴを表示 (L)'],
    ['Clear', '지우기', 'クリア'], ['All', '전체', 'すべて'], ['Slide', '슬라이드', 'スライド'],
    ['Clear everything (Esc)', '모두 지우기 (Esc)', 'すべてクリア (Esc)'], ['Hide slide text (C)', '슬라이드 텍스트 숨기기 (C)', 'スライドの文字を隠す (C)'], ['Remove media (M)', '미디어 제거 (M)', 'メディアを消す (M)'],
    ['Restart video', '동영상 처음부터', '動画を最初から'], ['Pause / play video', '동영상 일시정지/재생', '動画の一時停止/再生'],
    ['Stage display', '무대 화면', 'ステージディスプレイ'], ['Timers', '타이머', 'タイマー'], ['Messages', '메시지', 'メッセージ'], ['Macros', '매크로', 'マクロ'],
    ['Messages to the stage', '무대로 보내는 메시지', 'ステージへのメッセージ'],
    ['Stage screens', '무대 화면', 'ステージスクリーン'], ['Screens…', '화면…', 'スクリーン…'],
    ["Change a screen's layout here, or set up macros that switch layouts in one click.", '여기서 화면 레이아웃을 바꾸거나, 한 번에 레이아웃을 바꾸는 매크로를 만드세요.', 'ここでレイアウトを変更するか、ワンクリックで切り替えるマクロを作成できます。'],
    ['New timer', '새 타이머', '新しいタイマー'], ['📺 picks the timer the stage display shows.', '📺로 무대 화면에 표시할 타이머를 고릅니다.', '📺でステージに表示するタイマーを選びます。'],
    ['Message to stage', '무대 메시지', 'ステージへのメッセージ'], ['Type a message for the stage only…', '무대에만 보낼 메시지를 입력하세요…', 'ステージだけに表示するメッセージ…'],
    ['5 minutes left', '5분 남았습니다', '残り5分'], ['Please wrap up', '마무리해 주세요', 'まとめてください'], ['Slow down', '천천히', 'ゆっくり'],
    ['Speak up / mic', '크게 / 마이크', '大きな声で / マイク'], ['Repeat chorus', '후렴 반복', 'サビを繰り返す'], ['Go to ending', '엔딩으로', 'エンディングへ'],
    ['Flash', '깜박임', '点滅'], ['Hide', '숨기기', '隠す'],
    ['New macro', '새 매크로', '新しいマクロ'], ['Click a macro to run it. Hover and click ✎ to edit.', '매크로를 클릭하면 실행됩니다. 마우스를 올리고 ✎를 눌러 편집하세요.', 'クリックでマクロを実行します。✎で編集します。'],
    ['No timers. Click ＋ to add one.', '타이머가 없습니다. ＋를 눌러 추가하세요.', 'タイマーがありません。＋で追加します。'],
    ['No macros. Click ＋ to make one.', '매크로가 없습니다. ＋를 눌러 만드세요.', 'マクロがありません。＋で作成します。'],
    ['No stage screens. Add one in Screens…', '무대 화면이 없습니다. 화면…에서 추가하세요', 'ステージスクリーンがありません。スクリーン…で追加します'],
    ['No actions. Click ＋ Add action.', '동작이 없습니다. ＋ 동작 추가를 누르세요.', 'アクションがありません。＋ アクションを追加 を押してください。'],
    // stage layouts
    ['Current + Next', '현재 + 다음', '現在 + 次'], ['Slide images', '슬라이드 이미지', 'スライド画像'], ['Lyrics (large)', '가사 (크게)', '歌詞（大）'], ['Speaker timer', '설교자 타이머', 'スピーカータイマー'],
    ['Current', '현재', '現在'], ['Next', '다음', '次'], ['Current slide', '현재 슬라이드', '現在のスライド'], ['Next slide', '다음 슬라이드', '次のスライド'],
    // timers
    ['Name', '이름', '名前'], ['Type', '종류', '種類'], ['Duration', '시간', '時間'], ['Time', '시각', '時刻'],
    ['⏲ Countdown timer', '⏲ 카운트다운 타이머', '⏲ カウントダウンタイマー'], ['⏰ Countdown to time', '⏰ 지정 시각까지', '⏰ 指定時刻まで'], ['⏱ Elapsed time', '⏱ 경과 시간', '⏱ 経過時間'],
    ['Allows overrun', '시간 초과 허용', '超過を許可'], ['Delete timer', '타이머 삭제', 'タイマーを削除'],
    ['Show this timer on the stage display', '이 타이머를 무대 화면에 표시', 'このタイマーをステージに表示'], ['Reset', '초기화', 'リセット'], ['Start', '시작', 'スタート'], ['Pause', '일시정지', '一時停止'],
    ['Countdown 1', '카운트다운 1', 'カウントダウン 1'], ['Countdown to service', '예배 시작까지', '礼拝開始まで'], ['Elapsed Time', '경과 시간', '経過時間'],
    ['Sermon', '설교', '説教'], ['Wrap Up', '마무리', 'まとめ'], ['Timer', '타이머', 'タイマー'],
    // macros
    ['Stage display layout', '무대 화면 레이아웃', 'ステージのレイアウト'], ['Start timer', '타이머 시작', 'タイマー開始'], ['Stop timer', '타이머 정지', 'タイマー停止'],
    ['Reset timer', '타이머 초기화', 'タイマーをリセット'], ['Reset and start timer', '타이머 초기화 후 시작', 'リセットしてタイマー開始'],
    ['Show timer on stage', '무대에 타이머 표시', 'ステージにタイマーを表示'], ['Show stage message', '무대 메시지 표시', 'ステージメッセージを表示'], ['Hide stage message', '무대 메시지 숨기기', 'ステージメッセージを隠す'],
    ['Clear all', '모두 지우기', 'すべてクリア'], ['Clear slide text', '슬라이드 텍스트 지우기', 'スライドの文字を消す'], ['Clear media', '미디어 지우기', 'メディアを消す'],
    ['Black screen on/off', '검은 화면 켜기/끄기', 'ブラック画面オン/オフ'], ['Logo on/off', '로고 켜기/끄기', 'ロゴのオン/オフ'],
    ['Audience screens on', '청중 화면 켜기', 'オーディエンス画面オン'], ['Audience screens off', '청중 화면 끄기', 'オーディエンス画面オフ'],
    ['Stage screens on', '무대 화면 켜기', 'ステージ画面オン'], ['Stage screens off', '무대 화면 끄기', 'ステージ画面オフ'],
    ['All stage screens', '모든 무대 화면', 'すべてのステージ画面'], ['No timer', '타이머 없음', 'タイマーなし'], ['No actions yet', '아직 동작이 없습니다', 'アクションはまだありません'],
    ['Message', '메시지', 'メッセージ'], ['Macro', '매크로', 'マクロ'], ['Actions (run top to bottom)', '동작 (위에서 아래로 실행)', 'アクション（上から順に実行）'],
    ['Name, e.g. Stage Display – Vocals', '이름 (예: 무대 화면 – 보컬)', '名前（例：ステージ – ボーカル）'], ['＋ Add action', '＋ 동작 추가', '＋ アクションを追加'],
    ['Delete', '삭제', '削除'], ['Run now', '지금 실행', '今すぐ実行'], ['Cancel', '취소', 'キャンセル'], ['Save', '저장', '保存'], ['Remove', '제거', '削除'],
    ['Stage Display – Vocals', '무대 화면 – 보컬', 'ステージ – ボーカル'], ['Stage Display – Band / Video', '무대 화면 – 밴드 / 영상', 'ステージ – バンド / 映像'],
    ['Stage Display – Current + Next', '무대 화면 – 현재 + 다음', 'ステージ – 現在 + 次'], ['Stage Display – Teaching Countdown', '무대 화면 – 설교 카운트다운', 'ステージ – 説教カウントダウン'],
    ['End of service', '예배 마침', '礼拝終了'],
    // screens
    ['Screen Configuration', '화면 구성', 'スクリーン構成'], ['Identify:', '식별:', '識別:'], ['Done', '완료', '完了'],
    ['Audience', '청중', 'オーディエンス'], ['Add an audience screen', '청중 화면 추가', 'オーディエンス画面を追加'], ['Add a stage screen', '무대 화면 추가', 'ステージ画面を追加'],
    ['Remove screen', '화면 제거', 'スクリーンを削除'], ['Your displays — click one to send this screen there', '연결된 디스플레이 — 클릭하면 이 화면을 그곳으로 보냅니다', '接続中のディスプレイ — クリックでこの画面を割り当て'],
    ['Output', '출력', '出力先'], ['Resolution', '해상도', '解像度'], ['Stage layout', '무대 레이아웃', 'ステージのレイアウト'],
    ["“Automatic” picks the next free display that isn't showing the PulpitShow controls. “Window” opens a normal window, which is handy for testing on one screen.",
      '“자동”은 PulpitShow 조작 화면이 아닌 빈 디스플레이를 고릅니다. “창”은 일반 창으로 열려 화면 하나로 테스트할 때 편리합니다.',
      '「自動」は PulpitShow の操作画面以外の空いているディスプレイを選びます。「ウィンドウ」は通常のウィンドウで開き、1画面でのテストに便利です。'],
    ['Automatic', '자동', '自動'], ['Window (for testing)', '창 (테스트용)', 'ウィンドウ（テスト用）'], ['Window', '창', 'ウィンドウ'],
    ['Audience screen', '청중 화면', 'オーディエンス画面'], ['Stage screen', '무대 화면', 'ステージ画面'], ['Matches display', '디스플레이에 맞춤', 'ディスプレイに合わせる'],
    ['Main Projector', '메인 프로젝터', 'メインプロジェクター'], ['PulpitShow controls', 'PulpitShow 조작 화면', 'PulpitShow 操作画面'], ['No audience screens', '청중 화면 없음', 'オーディエンス画面なし'], ['No stage screens', '무대 화면 없음', 'ステージ画面なし'],
    ['Match output screen', '출력 화면에 맞춤', '出力画面に合わせる'],
    // settings
    ['Screens & resolution', '화면 및 해상도', 'スクリーンと解像度'], ['Open Screen Configuration…', '화면 구성 열기…', 'スクリーン構成を開く…'],
    ['24-hour clock on stage', '무대 시계 24시간제', 'ステージの時計を24時間表示'], ['Text style', '텍스트 스타일', '文字のスタイル'],
    ['Open the Shape & Text editor…', '도형 및 텍스트 편집기 열기…', '図形とテキストのエディターを開く…'], ['Transition (ms)', '전환 (ms)', 'トランジション (ms)'],
    ['Background', '배경', '背景'], ['Solid colour', '단색', '単色'], ['Image', '이미지', '画像'], ['Video (loops)', '동영상 (반복)', '動画（ループ）'],
    ['Background colour', '배경색', '背景色'], ['Background file', '배경 파일', '背景ファイル'], ['Browse…', '찾아보기…', '参照…'],
    ['Darken background', '배경 어둡게', '背景を暗くする'], ['Logo (for the Logo button)', '로고 (로고 버튼용)', 'ロゴ（ロゴボタン用）'], ['Changes apply live.', '변경 사항은 바로 적용됩니다.', '変更はすぐに反映されます。'],
    ['none', '없음', 'なし'],
    // song + text editors
    ['Title', '제목', 'タイトル'], ['Author / CCLI # (optional)', '작사·작곡 / CCLI 번호 (선택)', '作者 / CCLI番号（任意）'],
    ['Text slides', '텍스트 슬라이드', 'テキストスライド'], ['Title (shown in the playlist only)', '제목 (재생목록에만 표시)', 'タイトル（プレイリストにのみ表示）'],
    ['Type text here. Leave a blank line to start a new slide.\nLines starting with // are stage-only notes.', '여기에 입력하세요. 빈 줄은 새 슬라이드입니다.\n//로 시작하는 줄은 무대에만 보이는 메모입니다.', 'ここに入力します。空行で新しいスライドになります。\n// で始まる行はステージだけのメモです。'],
    ['Save to playlist', '재생목록에 저장', 'プレイリストに保存'], ['Untitled song', '제목 없는 찬양', '無題の曲'], ['Missing song', '없는 찬양', '見つからない曲'],
    // theme editor
    ['Shape & Text', '도형 및 텍스트', '図形とテキスト'], ['What this style applies to', '이 스타일이 적용되는 대상', 'このスタイルの適用先'],
    ['Start from a layout', '레이아웃에서 시작', 'レイアウトから始める'], ['Layout presets…', '레이아웃 프리셋…', 'レイアウトのプリセット…'],
    ['Copy Style', '스타일 복사', 'スタイルをコピー'], ['Paste Style', '스타일 붙여넣기', 'スタイルを貼り付け'], ['Back to the default theme', '기본 테마로 되돌리기', '既定のテーマに戻す'],
    ['Drag the box to move it, drag a corner to resize. Hold Shift to turn off snapping. Arrow keys nudge it.', '상자를 끌어 옮기고 모서리를 끌어 크기를 바꿉니다. Shift를 누르면 맞춤이 꺼집니다. 화살표 키로 미세 이동합니다.', 'ボックスをドラッグで移動、角をドラッグでサイズ変更。Shiftでスナップを解除、矢印キーで微調整します。'],
    ['Shape', '도형', '図形'], ['Align left', '왼쪽 정렬', '左揃え'], ['Centre horizontally', '가로 가운데', '左右中央'], ['Align right', '오른쪽 정렬', '右揃え'],
    ['Align top', '위쪽 정렬', '上揃え'], ['Centre vertically', '세로 가운데', '上下中央'], ['Align bottom', '아래쪽 정렬', '下揃え'], ['Fill the screen', '화면 채우기', '画面いっぱい'],
    ['Position', '위치', '位置'], ['Width', '너비', '幅'], ['Height', '높이', '高さ'], ['Lock aspect ratio', '비율 고정', '縦横比を固定'],
    ['Transform', '변형', '変形'], ['Rotation °', '회전 °', '回転 °'], ['Corner radius', '모서리 둥글기', '角の丸み'], ['Opacity', '불투명도', '不透明度'], ['Padding', '여백', '余白'],
    ['Fill', '채우기', '塗り'], ['Colour', '색', '色'], ['Stroke', '외곽선', '線'], ['Shadow', '그림자', '影'], ['Blur', '흐림', 'ぼかし'], ['Feathering', '가장자리 흐림', 'フェザー'],
    ['Amount', '정도', '量'], ['Background blur', '배경 흐림', '背景のぼかし'], ['Visibility (show the text box)', '표시 (텍스트 상자 보이기)', '表示（テキストボックスを表示）'],
    ['Font', '글꼴', 'フォント'], ['Thin', '가늘게', '細字'], ['Light', '얇게', 'ライト'], ['Regular', '보통', '標準'], ['Medium', '중간', 'ミディアム'], ['Semibold', '약간 굵게', 'セミボールド'],
    ['Bold', '굵게', '太字'], ['Extra bold', '아주 굵게', '極太'], ['Italic', '기울임', '斜体'], ['Underline', '밑줄', '下線'], ['Strikethrough', '취소선', '取り消し線'], ['Text size', '글자 크기', '文字サイズ'],
    ['Capitalization', '대소문자', '大文字・小文字'], ['None', '없음', 'なし'], ['All Caps', '모두 대문자', 'すべて大文字'], ['lowercase', '소문자', '小文字'], ['Title Case', '단어 첫 글자 대문자', '単語の先頭を大文字'],
    ['Text Color', '텍스트 색', '文字色'], ['Text Gradient', '텍스트 그라데이션', '文字グラデーション'], ['Media Fill', '미디어 채우기', 'メディア塗り'],
    ['From', '시작', '開始'], ['To', '끝', '終了'], ['Angle', '각도', '角度'], ['Choose an image…', '이미지를 선택하세요…', '画像を選択…'],
    ['Scaling', '크기 조정', 'スケーリング'], ['Scale down to fit', '맞게 줄이기', '収まるように縮小'], ['None (fixed size)', '없음 (고정 크기)', 'なし（固定サイズ）'],
    ['Left', '왼쪽', '左'], ['Centre', '가운데', '中央'], ['Right', '오른쪽', '右'], ['Justify', '양쪽 맞춤', '両端揃え'], ['Top', '위', '上'], ['Middle', '가운데', '中央'], ['Bottom', '아래', '下'],
    ['Line spacing', '줄 간격', '行間'], ['Letter', '자간', '字間'], ['Scripture reference', '성경 출처', '聖書の引用箇所'],
    ['Bottom of screen', '화면 아래', '画面の下'], ['Top of screen', '화면 위', '画面の上'], ['Under the text, in the box', '텍스트 아래 (상자 안)', '文字の下（ボックス内）'],
    ['Full screen', '전체 화면', '全画面'], ['Lower third (livestream)', '하단 자막 (생중계)', '下三分の一（配信用）'], ['Top third', '상단', '上三分の一'], ['Left half', '왼쪽 절반', '左半分'], ['Centred card', '가운데 카드', '中央カード'],
    ['Default theme — all slides', '기본 테마 — 모든 슬라이드', '既定のテーマ — すべてのスライド'],
    // toasts / dialogs
    ['Open something first.', '먼저 항목을 여세요.', '先に何か開いてください。'], ['Playlist saved', '재생목록을 저장했습니다', 'プレイリストを保存しました'],
    ['Style copied', '스타일을 복사했습니다', 'スタイルをコピーしました'], ['Style pasted', '스타일을 붙여넣었습니다', 'スタイルを貼り付けました'], ['Copy a style first.', '먼저 스타일을 복사하세요.', '先にスタイルをコピーしてください。'],
    ['Now using the default theme', '이제 기본 테마를 사용합니다', '既定のテーマを使用しています'], ['Choose a logo in Settings first.', '먼저 설정에서 로고를 선택하세요.', '先に設定でロゴを選んでください。'],
    ['Open a song or text item to edit it.', '편집할 찬양이나 텍스트 항목을 여세요.', '編集する曲やテキストを開いてください。'], ['Only songs and text slides can be edited.', '찬양과 텍스트 슬라이드만 편집할 수 있습니다.', '編集できるのは曲とテキストスライドだけです。'],
    ['Delete this song from the library?', '이 찬양을 목록에서 삭제할까요?', 'この曲をライブラリから削除しますか？'],
    ['Reset the default theme to PulpitShow’s original style?', '기본 테마를 PulpitShow 원래 스타일로 되돌릴까요?', '既定のテーマを PulpitShow の元のスタイルに戻しますか？'],
    ['This display shows the PulpitShow controls. Send this screen there anyway? It will cover the controls.', '이 디스플레이에는 PulpitShow 조작 화면이 있습니다. 그래도 보낼까요? 조작 화면이 가려집니다.', 'このディスプレイには PulpitShow の操作画面があります。それでも割り当てますか？操作画面が隠れます。'],
    ['Clear the service order?', '예배 순서를 지울까요?', '礼拝の順序を消去しますか？'],
    ['Language', '언어', '言語']
  ];
  // Messages that contain names or numbers
  const P = [
    [/^(\d+) items?$/, ['$1개 항목', '$1 項目']],
    [/^Remote \((\d+)\)$/, ['리모컨 ($1)', 'リモコン ($1)']],
    [/^(\d+) devices connected$/, ['기기 $1대 연결됨', '$1 台のデバイスが接続中']],
    [/^(\d+) slides?$/, ['$1개 슬라이드', '$1 スライド']],
    [/^([\d,]+) verses? found \(showing 300\)$/, ['$1절 찾음 (300개 표시)', '$1 節見つかりました（300件を表示）']],
    [/^([\d,]+) verses? found$/, ['$1절 찾음', '$1 節見つかりました']],
    [/^Added “(.+)” to (.+)$/, ['“$1”을(를) $2에 추가했습니다', '「$1」を $2 に追加しました']],
    [/^Ran “(.+)”$/, ['“$1” 실행됨', '「$1」を実行しました']],
    [/^Opened “(.+)”$/, ['“$1”을(를) 열었습니다', '「$1」を開きました']],
    [/^Imported (.+)$/, ['$1을(를) 가져왔습니다', '$1 を読み込みました']],
    [/^Could not import: (.+)$/, ['가져오지 못했습니다: $1', '読み込めませんでした: $1']],
    [/^Delete the playlist “(.+)”\?$/, ['재생목록 “$1”을(를) 삭제할까요?', 'プレイリスト「$1」を削除しますか？']],
    [/^Delete the media folder “(.+)”\? The files stay on your computer\.$/, ['미디어 폴더 “$1”을(를) 삭제할까요? 파일은 컴퓨터에 그대로 남습니다.', 'メディアフォルダー「$1」を削除しますか？ファイルはパソコンに残ります。']],
    [/^Delete the macro “(.+)”\?$/, ['매크로 “$1”을(를) 삭제할까요?', 'マクロ「$1」を削除しますか？']],
    [/^Delete “(.+)”\?$/, ['“$1”을(를) 삭제할까요?', '「$1」を削除しますか？']],
    [/^Remove “(.+)”\?$/, ['“$1”을(를) 제거할까요?', '「$1」を削除しますか？']],
    [/^This song only — (.+)$/, ['이 찬양만 — $1', 'この曲だけ — $1']],
    [/^This playlist item only — (.+)$/, ['이 재생목록 항목만 — $1', 'このプレイリスト項目だけ — $1']],
    [/^(.+) has (\d+) chapters\.$/, ['$1은(는) $2장까지 있습니다.', '$1 は $2 章までです。']],
    [/^(.+) (\d+) has (\d+) verses\.$/, ['$1 $2장은 $3절까지 있습니다.', '$1 $2 章は $3 節までです。']],
    [/^Book: (.+) — add a chapter number$/, ['책: $1 — 장 번호를 입력하세요', '書: $1 — 章の番号を入力してください']],
    [/^Display (\d+)$/, ['디스플레이 $1', 'ディスプレイ $1']],
    [/^Display (\d+) — (\S+)( \(primary\))?$/, (m, l) => (l === 'ko' ? `디스플레이 ${m[1]} — ${m[2]}` : `ディスプレイ ${m[1]} — ${m[2]}`) + (m[3] ? (l === 'ko' ? ' (주 모니터)' : '（メイン）') : '')],
    [/^Screen (\d+)$/, ['화면 $1', 'スクリーン $1']],
    [/^Stage Screen (\d+)$/, ['무대 화면 $1', 'ステージスクリーン $1']],
    [/^Countdown (\d+)$/, ['카운트다운 $1', 'カウントダウン $1']],
    [/^⏲ (\S+) countdown$/, ['⏲ $1 카운트다운', '⏲ $1 カウントダウン']],
    [/^⏰ Countdown to (\S+)$/, ['⏰ $1까지', '⏰ $1 まで']],
    [/^currently (.+)$/, (m, l) => (l === 'ko' ? '현재 ' : '現在 ') + t(m[1])],
    [/^(\S+) \(primary\)$/, ['$1 (주 모니터)', '$1（メイン）']],
    [/^(\d+)\s*×\s*(\d+) · primary$/, ['$1×$2 · 주 모니터', '$1×$2 · メイン']],
    [/^Message: “(.+)”$/, ['메시지: “$1”', 'メッセージ:「$1」']],
    [/^No media in “(.+)” yet\. Click ＋ Add files to add images or videos\.$/, ['“$1”에 미디어가 없습니다. ＋ 파일 추가로 이미지나 동영상을 넣으세요.', '「$1」にメディアはまだありません。＋ ファイルを追加 で画像や動画を追加します。']]
  ];
  // Whole messages with markup (word order differs between languages)
  const HTML = {
    refHint: ['Type a reference and press <kbd>Enter</kbd> to go live.', '성경 구절을 입력하고 <kbd>Enter</kbd>를 누르면 송출됩니다.', '聖書箇所を入力して <kbd>Enter</kbd> で表示します。'],
    refOk: ['→ {label} <span style="opacity:.7">({id})</span> · <kbd>Enter</kbd> to go live', '→ {label} <span style="opacity:.7">({id})</span> · <kbd>Enter</kbd>로 송출', '→ {label} <span style="opacity:.7">({id})</span> · <kbd>Enter</kbd> で表示'],
    welcome: ['Pick a <b>playlist item</b> on the left, a passage in the <b>Bible</b> drawer below, or a <b>song</b>.<br><kbd>→</kbd>/<kbd>Space</kbd> next · <kbd>←</kbd> previous · <kbd>B</kbd> black · <kbd>C</kbd> clear slide · <kbd>M</kbd> clear media · <kbd>L</kbd> logo · <kbd>Esc</kbd> clear all · <kbd>F5</kbd> output · <kbd>Ctrl+F</kbd> Bible',
      '왼쪽의 <b>재생목록 항목</b>, 아래 <b>성경</b>의 본문, 또는 <b>찬양</b>을 고르세요.<br><kbd>→</kbd>/<kbd>Space</kbd> 다음 · <kbd>←</kbd> 이전 · <kbd>B</kbd> 검은 화면 · <kbd>C</kbd> 슬라이드 지우기 · <kbd>M</kbd> 미디어 지우기 · <kbd>L</kbd> 로고 · <kbd>Esc</kbd> 모두 지우기 · <kbd>F5</kbd> 송출 · <kbd>Ctrl+F</kbd> 성경',
      '左の<b>プレイリスト項目</b>、下の<b>聖書</b>の箇所、または<b>曲</b>を選んでください。<br><kbd>→</kbd>/<kbd>Space</kbd> 次 · <kbd>←</kbd> 前 · <kbd>B</kbd> ブラック · <kbd>C</kbd> スライドを消す · <kbd>M</kbd> メディアを消す · <kbd>L</kbd> ロゴ · <kbd>Esc</kbd> すべてクリア · <kbd>F5</kbd> 出力 · <kbd>Ctrl+F</kbd> 聖書'],
    emptyPlaylist: ['This playlist is empty.<br>Open a passage, song, text or media and click <b>＋ Add to playlist</b>.', '재생목록이 비어 있습니다.<br>본문, 찬양, 텍스트, 미디어를 열고 <b>＋ 재생목록에 추가</b>를 누르세요.', 'このプレイリストは空です。<br>箇所・曲・テキスト・メディアを開き、<b>＋ プレイリストに追加</b> を押してください。'],
    emptyMedia: ['No media in “{name}” yet. Click <b>＋ Add files</b> to add images or videos.', '“{name}”에 미디어가 없습니다. <b>＋ 파일 추가</b>로 이미지나 동영상을 넣으세요.', '「{name}」にメディアはまだありません。<b>＋ ファイルを追加</b> で画像や動画を追加します。'],
    emptySongs: ['No songs found. Click <b>＋ New song</b>.', '찬양이 없습니다. <b>＋ 새 찬양</b>을 누르세요.', '曲が見つかりません。<b>＋ 新しい曲</b> を押してください。'],
    emptySlides: ['This item has no slides.', '이 항목에는 슬라이드가 없습니다.', 'この項目にはスライドがありません。']
  };
  const LANGS = { en: 'English', ko: '한국어', ja: '日本語' };
  const IDX = { ko: 1, ja: 2 };
  const map = { ko: new Map(), ja: new Map() };
  for (const row of T) { map.ko.set(row[0], row[1]); map.ja.set(row[0], row[2]); }
  let lang = 'en';

  function t(s) {
    if (lang === 'en' || s == null) return s;
    const str = String(s);
    const trimmed = str.trim(); if (!trimmed) return str;
    const lead = str.slice(0, str.indexOf(trimmed)), tail = str.slice(str.indexOf(trimmed) + trimmed.length);
    const hit = map[lang].get(trimmed);
    if (hit != null) return lead + hit + tail;
    for (const [re, rep] of P) {
      const m = trimmed.match(re);
      if (m) return lead + (typeof rep === 'function' ? rep(m, lang) : trimmed.replace(re, rep[IDX[lang] - 1])) + tail;
    }
    // compound labels like "1920 × 1080 · Window" or "All stage screens → Lyrics (large)"
    for (const sep of [' · ', ' → ', ' — ', ': ']) {
      if (trimmed.includes(sep)) {
        const parts = trimmed.split(sep), out = parts.map(p => t(p));
        if (out.some((o, i) => o !== parts[i])) return lead + out.join(sep) + tail;
      }
    }
    return str;
  }
  function html(key, vars = {}) {
    const row = HTML[key]; if (!row) return key;
    let s = row[lang === 'ko' ? 1 : lang === 'ja' ? 2 : 0];
    for (const [k, v] of Object.entries(vars)) s = s.split('{' + k + '}').join(v);
    return s;
  }

  // ---- DOM translation (keeps the English original so the language can be switched back) ----
  const SKIP = 'script,style,textarea,.ps-host,#verses,#searchResults,[data-noi18n],.slide-text';
  // For each node remember the English source and the text we last wrote. If the node
  // still shows what we wrote, it's ours; anything else is new source text from the app.
  const orig = new WeakMap();
  function tNode(n) {
    const p = n.parentElement; if (!p || p.closest(SKIP)) return;
    let r = orig.get(n);
    if (!r || (n.nodeValue !== r.out && n.nodeValue !== r.src)) { r = { src: n.nodeValue, out: n.nodeValue }; orig.set(n, r); }
    const v = t(r.src); r.out = v; if (v !== n.nodeValue) n.nodeValue = v;
  }
  function tAttrs(el) {
    if (el.closest && el.closest(SKIP)) return;
    for (const a of ['title', 'placeholder']) {
      if (!el.hasAttribute || !el.hasAttribute(a)) continue;
      const key = 'data-en-' + a, outKey = 'data-tr-' + a;
      let o = el.getAttribute(key);
      const cur = el.getAttribute(a);
      if (o == null || (cur !== el.getAttribute(outKey) && cur !== o)) { o = cur; el.setAttribute(key, o); }
      const v = t(o); el.setAttribute(outKey, v); if (v !== cur) el.setAttribute(a, v);
    }
  }
  function apply(root = document.body) {
    if (!root) return;
    if (root.nodeType === 3) return tNode(root);
    if (root.nodeType !== 1) return;
    tAttrs(root);
    const w = document.createTreeWalker(root, NodeFilter.SHOW_TEXT | NodeFilter.SHOW_ELEMENT);
    let n;
    while ((n = w.nextNode())) { if (n.nodeType === 3) tNode(n); else tAttrs(n); }
  }
  let obs = null;
  function watch() {
    if (obs) return;
    obs = new MutationObserver(muts => {
      for (const m of muts) {
        if (m.type === 'characterData') tNode(m.target);
        else if (m.type === 'attributes') tAttrs(m.target);
        else m.addedNodes.forEach(apply);
      }
    });
    obs.observe(document.body, { childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ['title', 'placeholder'] });
  }
  function setLang(l) {
    lang = LANGS[l] ? l : 'en';
    document.documentElement.lang = lang;
    apply(document.body); watch();
  }
  function locale() { return lang === 'ko' ? 'ko-KR' : lang === 'ja' ? 'ja-JP' : undefined; }

  root.I18N = { t, html, apply, setLang, locale, LANGS, get lang() { return lang; } };
})(window);
