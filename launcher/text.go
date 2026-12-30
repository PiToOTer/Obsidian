package main

// Textes : francais, anglais, russe.
var langs = []string{"fr", "en", "ru"}

var texts = map[string][3]string{
	"search":    {"Recherche du jeu sur ce PC…", "Looking for the game on this PC…", "Поиск игры на этом ПК…"},
	"none":      {"Jeu introuvable", "Game not found", "Игра не найдена"},
	"nonehelp":  {"Clique sur « Choisir » et montre le programme avec lequel tu lances le jeu.", "Click “Choose” and pick the program you start the game with.", "Нажмите «Выбрать» и укажите программу, которой вы запускаете игру."},
	"choose":    {"Choisir", "Choose", "Выбрать"},
	"install":   {"INSTALLER ET JOUER", "INSTALL AND PLAY", "УСТАНОВИТЬ И ИГРАТЬ"},
	"play":      {"JOUER", "PLAY", "ИГРАТЬ"},
	"only":      {"Installer sans jouer", "Install without playing", "Только установить"},
	"ready":     {"Prêt à installer.", "Ready to install.", "Готово к установке."},
	"installed": {"Obsidian est installé. Les mises à jour se font toutes seules.", "Obsidian is installed. It updates by itself.", "Obsidian установлен. Обновления ставятся сами."},
	"vicehook":  {"Installation de ViceHook…", "Installing ViceHook…", "Установка ViceHook…"},
	"obsidian":  {"Installation d'Obsidian…", "Installing Obsidian…", "Установка Obsidian…"},
	"done":      {"C'est installé ! Lance le jeu et appuie sur F3.", "Installed! Start the game and press F3.", "Установлено! Запустите игру и нажмите F3."},
	"starting":  {"Jeu lancé. En attente d'Obsidian…", "Game started. Waiting for Obsidian…", "Игра запущена. Ожидание Obsidian…"},
	"loaded":    {"ViceHook est chargé. En jeu, appuie sur F3 pour ouvrir le menu.", "ViceHook is loaded. In game, press F3 to open the menu.", "ViceHook загружен. В игре нажмите F3, чтобы открыть меню."},
	"notloaded": {"Le jeu n'a pas encore chargé les mods. Vérifie qu'ils sont activés dans ton port, ou choisis un autre dossier.", "The game hasn't loaded the mods yet. Check that they are turned on in your port, or choose another folder.", "Игра ещё не загрузила моды. Проверьте, что они включены в вашем порте, или выберите другую папку."},
	"foreign":   {"ViceHook d'un autre mod gardé tel quel. ", "Another mod's ViceHook was left as it is. ", "ViceHook другого мода оставлен без изменений. "},
	"reseau":    {"Téléchargement de ViceHook impossible. Vérifie ta connexion et réessaie.", "Can't download ViceHook. Check your connection and try again.", "Не удалось скачать ViceHook. Проверьте подключение и повторите."},
	"empreinte": {"Le fichier téléchargé est incorrect, il n'a pas été installé. Réessaie plus tard.", "The downloaded file is wrong, so it wasn't installed. Try again later.", "Скачанный файл повреждён и не был установлен. Повторите позже."},
	"verrou":    {"Un fichier est utilisé. Ferme le jeu, puis réessaie.", "A file is in use. Close the game and try again.", "Файл занят. Закройте игру и повторите."},
	"acces":     {"Windows ou l'antivirus refuse l'écriture dans le dossier mods.", "Windows or the antivirus blocks writing to the mods folder.", "Windows или антивирус запрещает запись в папку mods."},
	"desactive": {"ViceHook ou Obsidian est désactivé dans ton port. Réactive-le, puis réessaie.", "ViceHook or Obsidian is turned off in your port. Turn it on and try again.", "ViceHook или Obsidian отключён в вашем порте. Включите его и повторите."},
	"manuel":    {"Ce port demande d'ajouter ViceHook à la main dans sa page Mods. Le launcher ne peut pas le faire.", "This port needs ViceHook added by hand on its Mods page. The launcher can't do it.", "В этом порте ViceHook добавляется вручную на странице Mods. Лаунчер не может это сделать."},
	"sansmods":  {"Ce port ne charge pas les mods comme Obsidian.", "This port doesn't load mods like Obsidian.", "Этот порт не загружает моды вроде Obsidian."},
	"nerr":      {"Dans Nerr, page Mods, active « Load local DLL and ASI mods ».", "In Nerr, Mods page, turn on “Load local DLL and ASI mods”.", "В Nerr на странице Mods включите «Load local DLL and ASI mods»."},
	"revictory": {"Dans ReVIctory, ajoute VICTORY_MODS=1 dans Launch Overrides.", "In ReVIctory, add VICTORY_MODS=1 under Launch Overrides.", "В ReVIctory добавьте VICTORY_MODS=1 в Launch Overrides."},
	"nolaunch":  {"Installé, mais le jeu ne se lance pas. Ouvre-le comme d'habitude.", "Installed, but the game didn't start. Open it as usual.", "Установлено, но игра не запустилась. Откройте её как обычно."},
	"error":     {"Erreur : ", "Error: ", "Ошибка: "},
	"foot":      {"Mode histoire uniquement  ·  Aucun fichier du jeu fourni  ·  Utilise ViceHook", "Story mode only  ·  No game files provided  ·  Uses ViceHook", "Только сюжет  ·  Файлы игры не прилагаются  ·  Использует ViceHook"},
	"pickexe":   {"Choisis le programme avec lequel tu lances le jeu", "Pick the program you start the game with", "Выберите программу, которой вы запускаете игру"},
	"pickdir":   {"Choisis le dossier « mods » de ton port", "Pick your port's “mods” folder", "Выберите папку «mods» вашего порта"},
	"askmods":   {"Ce port n'est pas connu. Son dossier de mods est-il bien celui-ci ?\n\n", "This port isn't known. Is this its mods folder?\n\n", "Этот порт неизвестен. Это его папка модов?\n\n"},
	"programs":  {"Programmes", "Programs", "Программы"},
}

func tr(lang int, key string) string {
	if t, ok := texts[key]; ok {
		return t[lang]
	}
	return key
}
