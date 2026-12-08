/**
 * @file strings.h
 * @brief Translations and language metadata shared by the timer and its controls.
 */
#pragma once

/// @brief Localized text and language metadata for the interface.
namespace Strings
{
    /// @brief Indexes the language selector and each translation in the same order.
    enum Language
    {
        Russian,
        English,
        German,
        Korean,
        Chinese,
        French,
        LanguageCount
    };

    /// @brief Pairs a settings language code with its display name.
    struct LanguageOption
    {
        const wchar_t* code;
        const wchar_t* name;
    };

    /// @brief Lists supported languages in Language enumeration order.
    constexpr LanguageOption Languages[] = {
        {L"ru", L"Русский"}, {L"en", L"English"}, {L"de", L"Deutsch"},
        {L"ko", L"한국어"}, {L"zh-CN", L"简体中文"}, {L"fr", L"Français"}};
    static_assert(sizeof(Languages) / sizeof(*Languages) == LanguageCount);

    /// @brief Stores one wide string per language, indexed by Language.
    struct Translation
    {
        const wchar_t* values[LanguageCount];
    };

    constexpr Translation Empty = {L"", L"", L"", L"", L"", L""};

    constexpr Translation SaveFailure = {
        L"Не удалось сохранить настройки на диске.\nОни продолжат действовать до закрытия приложения.",
        L"Couldn’t save your settings to disk.\nThey will apply until you close the app.",
        L"Die Einstellungen konnten nicht gespeichert werden.\nSie gelten bis zum Schließen der App.",
        L"설정을 저장할 수 없습니다.\n앱을 닫을 때까지는 적용됩니다.",
        L"无法保存设置。\n这些设置在关闭应用前仍然有效。",
        L"Impossible d’enregistrer les réglages.\nIls resteront actifs jusqu’à la fermeture de l’application."};

    constexpr Translation SaveSettingsTitle = {
        L"Сохранение настроек",
        L"Save settings",
        L"Einstellungen speichern",
        L"설정 저장",
        L"保存设置",
        L"Enregistrement des réglages"};

    constexpr Translation StartupFailure = {
        L"Не удалось изменить ярлык в папке автозагрузки текущего пользователя.",
        L"Couldn’t update the shortcut in your Windows Startup folder.",
        L"Die Verknüpfung im Windows-Autostartordner konnte nicht geändert werden.",
        L"Windows 시작프로그램 폴더의 바로 가기를 변경할 수 없습니다.",
        L"无法更新 Windows 启动文件夹中的快捷方式。",
        L"Impossible de modifier le raccourci dans le dossier de démarrage de Windows."};

    constexpr Translation StartupTitle = {
        L"Запуск при входе в Windows",
        L"Start at sign-in",
        L"Bei Anmeldung starten",
        L"로그인 시 실행",
        L"登录时启动",
        L"Démarrage à la connexion"};

    constexpr Translation Running = {
        L"Идёт отсчёт",
        L"Running",
        L"Läuft",
        L"진행 중",
        L"计时中",
        L"En cours"};

    constexpr Translation Ready = {
        L"Ожидает старта",
        L"Ready to start",
        L"Startbereit",
        L"시작 대기 중",
        L"等待开始",
        L"Prêt à démarrer"};

    constexpr Translation Paused = {
        L"На паузе",
        L"Paused",
        L"Pausiert",
        L"일시 정지됨",
        L"已暂停",
        L"En pause"};

    constexpr Translation Dismiss = {
        L"Нажмите, чтобы скрыть",
        L"Click to dismiss",
        L"Zum Ausblenden klicken",
        L"클릭하여 닫기",
        L"点击关闭",
        L"Cliquer pour fermer"};

    constexpr Translation NotificationWindow = {
        L"Pomodoro — этап завершён",
        L"Pomodoro — interval complete",
        L"Pomodoro – Intervall beendet",
        L"Pomodoro — 구간 완료",
        L"番茄钟 — 计时结束",
        L"Pomodoro — intervalle terminé"};

    constexpr Translation OpenTimer = {
        L"Открыть таймер",
        L"Open timer",
        L"Timer öffnen",
        L"타이머 열기",
        L"打开计时器",
        L"Ouvrir le minuteur"};

    constexpr Translation BackToWork = {
        L"Пора вернуться к работе.",
        L"Time to get back to work.",
        L"Zeit, wieder an die Arbeit zu gehen.",
        L"다시 집중할 시간입니다.",
        L"该回到工作中了。",
        L"Il est temps de reprendre le travail."};

    constexpr Translation TakeABreak = {
        L"Пора отдохнуть и отвлечься от экрана.",
        L"Time to rest your eyes and step away from the screen.",
        L"Gönn deinen Augen eine Bildschirmpause.",
        L"화면에서 눈을 떼고 잠시 쉬세요.",
        L"离开屏幕，让眼睛休息一下。",
        L"Éloignez-vous de l’écran pour reposer vos yeux."};

    constexpr Translation AlreadyStarted = {
        L" Следующий этап уже начался.",
        L" The next interval has started.",
        L" Das nächste Intervall läuft bereits.",
        L" 다음 구간이 이미 시작되었습니다.",
        L"下一阶段已开始。",
        L" L’intervalle suivant a commencé."};

    constexpr Translation PressStart = {
        L" Нажмите «Старт» в таймере для продолжения.",
        L" Press Start in the timer to continue.",
        L" Zum Fortfahren im Timer auf „Start“ klicken.",
        L" 계속하려면 타이머에서 ‘시작’을 누르세요.",
        L"点击计时器中的“开始”以继续。",
        L" Cliquez sur « Démarrer » pour continuer."};

    constexpr Translation FocusComplete = {
        L"Рабочий интервал завершён",
        L"Focus interval complete",
        L"Fokuszeit beendet",
        L"집중 시간 완료",
        L"专注结束",
        L"Période de concentration terminée"};

    constexpr Translation BreakComplete = {
        L"Перерыв завершён",
        L"Break complete",
        L"Pause beendet",
        L"휴식 시간 완료",
        L"休息结束",
        L"Pause terminée"};

    constexpr Translation FocusPhase = {
        L"Рабочий интервал",
        L"Focus interval",
        L"Fokusintervall",
        L"집중 구간",
        L"专注时段",
        L"Intervalle de travail"};

    constexpr Translation ShortBreak = {
        L"Короткий перерыв",
        L"Short break",
        L"Kurze Pause",
        L"짧은 휴식",
        L"短休息",
        L"Pause courte"};

    constexpr Translation LongBreak = {
        L"Большой перерыв",
        L"Long break",
        L"Lange Pause",
        L"긴 휴식",
        L"长休息",
        L"Pause longue"};

    constexpr Translation PauseButton = {
        L"Ⅱ   Пауза",
        L"Ⅱ   Pause",
        L"Ⅱ   Pause",
        L"Ⅱ   일시 정지",
        L"Ⅱ   暂停",
        L"Ⅱ   Pause"};

    constexpr Translation ResumeButton = {
        L"▶   Продолжить",
        L"▶   Resume",
        L"▶   Fortsetzen",
        L"▶   계속",
        L"▶   继续",
        L"▶   Reprendre"};

    constexpr Translation StartButton = {
        L"▶   Начать",
        L"▶   Start",
        L"▶   Start",
        L"▶   시작",
        L"▶   开始",
        L"▶   Démarrer"};

    constexpr Translation FocusHint = {
        L"Работа: введите от 1 до 180 минут.",
        L"Focus time must be 1–180 minutes.",
        L"Fokuszeit: 1–180 Minuten eingeben.",
        L"집중 시간은 1~180분으로 설정하세요.",
        L"专注时间范围为 1–180 分钟。",
        L"Concentration : entre 1 et 180 minutes."};

    constexpr Translation ShortHint = {
        L"Короткий перерыв: от 1 до 180 минут.",
        L"Short breaks must be 1–180 minutes.",
        L"Kurze Pause: 1–180 Minuten eingeben.",
        L"짧은 휴식은 1~180분으로 설정하세요.",
        L"短休息时间范围为 1–180 分钟。",
        L"Pause courte : entre 1 et 180 minutes."};

    constexpr Translation LongHint = {
        L"Большой перерыв: от 1 до 180 минут.",
        L"Long breaks must be 1–180 minutes.",
        L"Lange Pause: 1–180 Minuten eingeben.",
        L"긴 휴식은 1~180분으로 설정하세요.",
        L"长休息时间范围为 1–180 分钟。",
        L"Pause longue : entre 1 et 180 minutes."};

    constexpr Translation CycleHint = {
        L"Цикл: введите от 1 до 12 интервалов.",
        L"Choose 1–12 focus intervals per cycle.",
        L"1–12 Fokusintervalle pro Zyklus eingeben.",
        L"주기당 집중 횟수는 1~12회로 설정하세요.",
        L"每轮可设置 1–12 个专注时段。",
        L"Choisissez 1 à 12 intervalles par cycle."};

    constexpr Translation IntervalHint = {
        L"Интервалы: 1–180 мин · Цикл: 1–12",
        L"Intervals: 1–180 min · Cycle: 1–12",
        L"Intervalle: 1–180 Min. · Zyklus: 1–12",
        L"구간: 1~180분 · 주기: 1~12회",
        L"时长：1–180 分钟 · 每轮：1–12 次",
        L"Intervalles : 1–180 min · Cycle : 1–12"};

    constexpr Translation ApplyPrompt = {
        L"Применение настроек начнёт новую сессию\nи обнулит счётчик завершённых интервалов. Продолжить?",
        L"Applying these settings will start a new session\nand reset the completed interval count. Continue?",
        L"Diese Einstellungen starten eine neue Sitzung und setzen den Intervallzähler zurück. Fortfahren?",
        L"설정을 적용하면 새 세션이 시작되고 완료 횟수가 초기화됩니다. 계속할까요?",
        L"应用设置将开始新会话，并重置已完成时段数。是否继续？",
        L"Appliquer ces réglages lancera une nouvelle session et remettra le compteur d’intervalles à zéro. Continuer ?"};

    constexpr Translation NewSession = {
        L"Новая сессия",
        L"New session",
        L"Neue Sitzung",
        L"새 세션",
        L"新会话",
        L"Nouvelle session"};

    constexpr Translation Start = {
        L"Старт",
        L"Start",
        L"Start",
        L"시작",
        L"开始",
        L"Démarrer"};

    constexpr Translation Reset = {
        L"Сброс",
        L"Reset",
        L"Zurücksetzen",
        L"초기화",
        L"重置",
        L"Réinitialiser"};

    constexpr Translation Skip = {
        L"Пропустить",
        L"Skip",
        L"Überspringen",
        L"건너뛰기",
        L"跳过",
        L"Passer"};

    constexpr Translation FocusMinutes = {
        L"Работа, мин",
        L"Focus, min",
        L"Fokus, Min.",
        L"집중 시간(분)",
        L"专注（分钟）",
        L"Travail (min)"};

    constexpr Translation ShortMinutes = {
        L"Короткий, мин",
        L"Short break, min",
        L"Kurze Pause, Min.",
        L"짧은 휴식(분)",
        L"短休息（分钟）",
        L"Pause courte (min)"};

    constexpr Translation LongMinutes = {
        L"Большой, мин",
        L"Long break, min",
        L"Lange Pause, Min.",
        L"긴 휴식(분)",
        L"长休息（分钟）",
        L"Pause longue (min)"};

    constexpr Translation CycleLength = {
        L"До большого, раз",
        L"Intervals per cycle",
        L"Intervalle je Zyklus",
        L"주기당 집중 횟수",
        L"每轮专注次数",
        L"Intervalles par cycle"};

    constexpr Translation Apply = {
        L"Применить настройки",
        L"Apply settings",
        L"Einstellungen übernehmen",
        L"설정 적용",
        L"应用设置",
        L"Appliquer les réglages"};

    constexpr Translation AutoStart = {
        L"Автостарт следующего этапа",
        L"Start the next interval automatically",
        L"Nächstes Intervall automatisch starten",
        L"다음 구간 자동 시작",
        L"自动开始下一阶段",
        L"Enchaîner automatiquement les intervalles"};

    constexpr Translation CloseToTray = {
        L"Сворачивать в трей при закрытии",
        L"Close to system tray",
        L"Beim Schließen im Infobereich behalten",
        L"닫을 때 시스템 트레이로 최소화",
        L"关闭时最小化到托盘",
        L"Réduire dans la zone de notification"};

    constexpr Translation Sound = {
        L"Звуковой сигнал",
        L"Play a sound",
        L"Signalton abspielen",
        L"알림음 재생",
        L"播放提示音",
        L"Jouer un son"};

    constexpr Translation StartAtLogin = {
        L"Запускать при входе в Windows",
        L"Start when I sign in to Windows",
        L"Bei Windows-Anmeldung starten",
        L"Windows 로그인 시 실행",
        L"登录 Windows 时启动",
        L"Lancer à la connexion Windows"};

    constexpr Translation Preview = {
        L"Проверить уведомление",
        L"Preview notification",
        L"Benachrichtigung testen",
        L"알림 미리 보기",
        L"预览通知",
        L"Tester la notification"};

    constexpr Translation Remaining = {
        L"ОСТАЛОСЬ",
        L"REMAINING",
        L"VERBLEIBEND",
        L"남은 시간",
        L"剩余时间",
        L"TEMPS RESTANT"};

    constexpr Translation Subtitle = {
        L"Интервальный таймер",
        L"Interval timer",
        L"Intervalltimer",
        L"인터벌 타이머",
        L"间歇计时器",
        L"Minuteur d’intervalles"};

    constexpr Translation Restored = {
        L"Сессия восстановлена. Продолжите, когда будете готовы.",
        L"Session restored. Resume when you’re ready.",
        L"Sitzung wiederhergestellt. Bei Bedarf fortsetzen.",
        L"세션을 복원했습니다. 준비되면 계속하세요.",
        L"会话已恢复。准备好后即可继续。",
        L"Session restaurée. Reprenez quand vous voulez."};

    constexpr Translation CompletedInCycle = {
        L"Завершено в цикле: ",
        L"Completed this cycle: ",
        L"In diesem Zyklus abgeschlossen: ",
        L"이번 주기 완료: ",
        L"本轮已完成：",
        L"Terminés dans ce cycle : "};

    constexpr Translation Of = {
        L" из ",
        L" of ",
        L" von ",
        L" / ",
        L" / ",
        L" sur "};

    constexpr Translation Shortcut = {
        L"Пробел — старт / пауза",
        L"Space to start or pause",
        L"Leertaste für Start / Pause",
        L"스페이스바로 시작 / 일시 정지",
        L"按空格键开始或暂停",
        L"Espace pour démarrer ou mettre en pause"};

    constexpr Translation SettingsHeading = {
        L"Настройки таймера",
        L"Timer settings",
        L"Timer-Einstellungen",
        L"타이머 설정",
        L"计时器设置",
        L"Réglages du minuteur"};

    constexpr Translation Today = {
        L"ИНТЕРВАЛЫ СЕГОДНЯ",
        L"POMODOROS TODAY",
        L"POMODOROS HEUTE",
        L"오늘의 뽀모도로",
        L"今日番茄数",
        L"POMODOROS DU JOUR"};

    constexpr Translation FocusToday = {
        L"ВРЕМЯ ФОКУСА СЕГОДНЯ",
        L"FOCUS TIME TODAY",
        L"FOKUSZEIT HEUTE",
        L"오늘의 집중 시간",
        L"今日专注时长",
        L"TEMPS DE TRAVAIL DU JOUR"};

    constexpr Translation Minutes = {
        L" мин",
        L" min",
        L" Min.",
        L"분",
        L" 分钟",
        L" min"};

    constexpr Translation CurrentSession = {
        L"ТЕКУЩАЯ СЕССИЯ",
        L"CURRENT SESSION",
        L"AKTUELLE SITZUNG",
        L"현재 세션",
        L"当前会话",
        L"SESSION EN COURS"};

    constexpr Translation Completed = {
        L" завершено",
        L" completed",
        L" abgeschlossen",
        L"회 완료",
        L" 次已完成",
        L" au total"};

    constexpr Translation SessionSaveFailure = {
        L"Не удалось сохранить сессию. Проверьте доступ к папке настроек.",
        L"Couldn’t save your session. Check access to the settings folder.",
        L"Sitzung konnte nicht gespeichert werden. Zugriff auf den Einstellungsordner prüfen.",
        L"세션을 저장할 수 없습니다. 설정 폴더의 접근 권한을 확인하세요.",
        L"无法保存会话。请检查设置文件夹的访问权限。",
        L"Impossible d’enregistrer la session. Vérifiez les droits d’accès au dossier des réglages."};

    constexpr Translation TimerFailure = {
        L"Не удалось создать системный таймер.",
        L"Couldn’t create the system timer.",
        L"Der Systemtimer konnte nicht erstellt werden.",
        L"시스템 타이머를 만들 수 없습니다.",
        L"无法创建系统计时器。",
        L"Impossible de créer le minuteur système."};

    constexpr Translation Error = {
        L"Ошибка",
        L"Error",
        L"Fehler",
        L"오류",
        L"错误",
        L"Erreur"};

    constexpr Translation PreviewTitle = {
        L"Проверка уведомления",
        L"Notification preview",
        L"Benachrichtigungsvorschau",
        L"알림 미리 보기",
        L"通知预览",
        L"Aperçu de la notification"};

    constexpr Translation PreviewBody = {
        L"Так выглядит уведомление о завершении этапа. Проверка не меняет текущий таймер.",
        L"This is how an interval ends. Your current timer keeps its place.",
        L"So sieht die Meldung am Intervallende aus. Der Timer läuft wie bisher weiter.",
        L"구간이 끝나면 이런 알림이 표시됩니다. 현재 타이머에는 영향을 주지 않습니다.",
        L"阶段结束时将显示这样的通知。预览不会影响当前计时。",
        L"Voici la notification de fin d’intervalle. Cet aperçu ne modifie pas le minuteur."};

    constexpr Translation SessionPrompt = {
        L"Начать новую сессию? Текущий этап и счётчики цикла будут сброшены.\nСтатистика за сегодня сохранится.",
        L"Start a new session? This will reset the current interval and cycle counts.\nToday’s statistics will be kept.",
        L"Neue Sitzung starten? Das aktuelle Intervall und die Zykluszähler werden zurückgesetzt.\nDie heutige Statistik bleibt erhalten.",
        L"새 세션을 시작할까요? 현재 구간과 주기 횟수가 초기화됩니다.\n오늘의 통계는 유지됩니다.",
        L"开始新会话？当前阶段和轮次计数将重置。\n今日统计将保留。",
        L"Démarrer une nouvelle session ? L’intervalle et les compteurs du cycle seront réinitialisés.\nLes statistiques du jour seront conservées."};

    constexpr Translation Pause = {
        L"Пауза",
        L"Pause",
        L"Pause",
        L"일시 정지",
        L"暂停",
        L"Pause"};

    constexpr Translation Resume = {
        L"Продолжить",
        L"Resume",
        L"Fortsetzen",
        L"계속",
        L"继续",
        L"Reprendre"};

    constexpr Translation Exit = {
        L"Выход",
        L"Exit",
        L"Beenden",
        L"종료",
        L"退出",
        L"Quitter"};

    constexpr Translation TrayFailure = {
        L"Не удалось добавить значок в трей. Окно останется открытым.",
        L"Couldn’t add the system tray icon. The window will stay open.",
        L"Das Symbol konnte nicht zum Infobereich hinzugefügt werden. Das Fenster bleibt geöffnet.",
        L"트레이 아이콘을 추가할 수 없습니다. 창은 열린 상태로 유지됩니다.",
        L"无法添加托盘图标。窗口将保持打开。",
        L"Impossible d’ajouter l’icône dans la zone de notification. La fenêtre reste ouverte."};

    constexpr Translation InstanceFailure = {
        L"Не удалось проверить запущенные экземпляры приложения.",
        L"Couldn’t check for a running instance of the app.",
        L"Es konnte nicht geprüft werden, ob die App bereits läuft.",
        L"앱이 이미 실행 중인지 확인할 수 없습니다.",
        L"无法检查应用是否已在运行。",
        L"Impossible de vérifier si l’application est déjà ouverte."};

    constexpr Translation Starting = {
        L"Другой экземпляр запускается. Повторите попытку через несколько секунд.",
        L"Another instance is starting. Try again in a few seconds.",
        L"Die App wird bereits gestartet. In einigen Sekunden erneut versuchen.",
        L"앱이 이미 시작 중입니다. 잠시 후 다시 시도하세요.",
        L"应用正在启动。请稍后再试。",
        L"L’application est en cours de démarrage. Réessayez dans quelques secondes."};
}
