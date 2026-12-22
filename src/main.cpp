#include "main.h"

#include <ncine/Application.h>
#include <ncine/AppConfiguration.h>
#include <ncine/FileSystem.h>
#include <ncine/IInputManager.h>
#include <ncine/InputEvents.h>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

// Для консоли (1 этап)
#if defined(_WIN32)
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#include <windows.h>
#elif !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
	#include <sys/select.h>
	#include <termios.h>
	#include <unistd.h>
#endif

// Размеры. Игра рисуется как будто в окне 320x180, а потом всё увеличено в 3 раза
const int TILE = 10;      // одна клетка уровня 10x10 пикселей
const int SCALE = 3;
const int SCREEN_W = 320;
const int SCREEN_H = 180;
const float HALF = 4;     // Тимур 8x8, половина = 4

// Физика (в пикселях в секунду)
const float WALK_SPEED = 70;
const float JUMP_SPEED = 200;
const float GRAVITY = 600;
const float BUG_SPEED = 20;
const float DASH_SPEED = 220;
const float DASH_TIME = 0.2f;

// Текст перед игрой. Enter — следующая страница
const int INTRO_PAGES = 4;
const char *introPages[INTRO_PAGES] = {
	"Тимур сказал друзьям: «Мне всё равно».\n\nИ проснулся в другом мире.",
	"Этот мир был копией нашего.\nТот же город, те же люди.\nСвои Алина и Егор.\n\nНо однажды здесь всем стало всё равно.",
	"То, чего никто не замечает,\nзабирает Обнуление.\n\nОно стёрло небо, цвета и форму вещей.\nОстался кривой мир,\nбудто нарисованный в Paint.",
	"Где-то здесь Алина. Найди её.\n\nСобирай пиксели: из них этот мир\nсобирает себя обратно.",
};

// Текст после второго уровня
const int OUTRO_PAGES = 4;
const char *outroPages[OUTRO_PAGES] = {
	"За Разломом не было ничего.\nТолько белый свет.\n\nАлина: Это твой выход, Тимур.",
	"Егор: Дальше мы не пойдём. Наш мир здесь.\n\nА в твоём тоже есть Алина и Егор.\nТе, кому ты сказал «мне всё равно».",
	"Тимур: Я понял.\nМне не всё равно.\n\nАлина: Тогда иди. И скажи это им,\nа не нам.",
	"Тимур шагнул в свет...\n\n...и проснулся.",
};

// Карты уровней, строки сверху вниз.
// # блок  ^ шипы  P старт  * пиксель  x жук  C чекпоинт
// A Алина  E Егор  F финиш
const int LEVEL_H = 18;

// Уровень 1: Кривой лес. Тут Тимур встречает Алину
const char *level1[LEVEL_H] = {
	"..............................................................................................................",
	"..............................................................................................................",
	"..............................................................................................................",
	"..............................................................................................................",
	"..............................................................................................................",
	"..............................................................................................................",
	"..............................................................................................................",
	"..............................................................................................................",
	".........................................................................................*....................",
	"........................................................................................###...................",
	"...........**............................................*..............................###...................",
	"..........####.........*......*..................*.........................*............###...................",
	"........................................*.*.............###.............................###..........*........",
	"..P...*.......................^^.#....x.....C.........#####.........x.....#^^..C....A...###....*.*.x......F...",
	"######################...#######################...##########...##############################################",
	"######################...#######################...##########...##############################################",
	"######################...#######################...##########...##############################################",
	"######################...#######################...##########...##############################################",
};

// Уровень 2: Серая равнина и Разлом. Тут Тимур встречает Егора
const char *level2[LEVEL_H] = {
	"........................................................................................................................",
	"........................................................................................................................",
	"........................................................................................................................",
	"........................................................................................................................",
	"........................................................................................................................",
	"........................................................................................................................",
	"...........................................**...........................................................................",
	"..........................................####..........................................................................",
	"........................................................................................................................",
	".............*.......................**.................................................................................",
	".............##.....................####....................*...........................................................",
	".............##.....*.....*......................*..........................................*..*..*.....................",
	".............##.........................................................*.....................................*.........",
	"..P...*.*....##...........^^.....x...................C....^^^^^...#...x...#...C.....E....................*.x.......F....",
	"###################...##########################...#######################################...........###################",
	"###################...##########################...#######################################...........###################",
	"###################...##########################...#######################################...........###################",
	"###################...##########################...#######################################...........###################",
};

// ===================== 1 этап: консоль =====================
// Тимур стал пикселем. Ходим по консоли, собираем биты (8 бит = 1 байт) и идём в портал.
// Этап проходится до того, как откроется окно игры.
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)

const int CON_W = 60;       // размер карты в символах
const int CON_H = 18;
const int SECTORS = 3;
const int BITS_ON_MAP = 4;  // сколько битов лежит на карте одновременно
const int MAX_LIGHT = 5;    // яркость — это здоровье Тимура

// Карты секторов. # стена  @ старт  % отсюда лезут жуки  > портал
const char *consoleMaps[SECTORS][CON_H] = {
	{
		"############################################################",
		"#@.....................#...................................#",
		"#......................#...................................#",
		"#......#####...........#..........######.........%.........#",
		"#......#...................................................#",
		"#......#..............................................######",
		"#..........................######..........................#",
		"#..................#............#..........................#",
		"#########..........#............#.........#................#",
		"#..................#......................#.......####.....#",
		"#..................######.................#................#",
		"#.......%..................................................#",
		"#.................................#####....................#",
		"#...........####......................#............>.......#",
		"#..............#......................#....................#",
		"#..............#...........%...............######..........#",
		"#..........................................................#",
		"############################################################",
	},
	{
		"############################################################",
		"#....................%.....................................#",
		"#.....#.....#.....#.....#.....#.....#.....#.....#.....#....#",
		"#.....#..%..#.....#.....#.....#.....#.....#..%..#.....#....#",
		"#.....###...#.....###...#.....###...#.....###...#.....###..#",
		"#.....#.....#.....#.....#.....#.....#.....#.....#.....#....#",
		"#.....#.....#.....#.....#.....#.....#.....#.....#.....#....#",
		"#..........................................................#",
		"#@............###...........................###............#",
		"#...............................###......................>.#",
		"#..........................................................#",
		"#.....#.....#.....#.....#.....#.....#.....#.....#.....#....#",
		"#.....#.....#.....#.....#.....#.....#.....#.....#.....#....#",
		"#.....#...###.....#...###.....#...###.....#...###.....#....#",
		"#.....#.....#.....#.....#..%..#.....#..%..#.....#.....#....#",
		"#.....#.....#.....#.....#.....#.....#.....#.....#.....#....#",
		"#..........................................................#",
		"############################################################",
	},
	{
		"############################################################",
		"#@.........................%...............................#",
		"#........................................................%.#",
		"#....########################..########################....#",
		"#....#................................................#....#",
		"#....#........########..######################....%...#....#",
		"#....#...###..#..............................#........#....#",
		"#....#........#........###############.......#........#....#",
		"#.................#...........>......#...#...#.............#",
		"#.............#...#....#.................#.................#",
		"#....#........#........###############.......#........#....#",
		"#....#...%....#..............................#..###...#....#",
		"#....#........#######################..#######........#....#",
		"#....#................................................#....#",
		"#....########################..########################....#",
		"#.%......................................................%.#",
		"#..........................................................#",
		"############################################################",
	},
};

const int sectorBytes[SECTORS] = { 2, 3, 3 };             // сколько байт собрать
const float sectorBugStep[SECTORS] = { 0.55f, 0.45f, 0.4f }; // раз во сколько секунд жук делает шаг
const bool sectorWipe[SECTORS] = { false, true, true };   // приходит ли Обнуление
const bool sectorDark[SECTORS] = { false, false, true };  // темно ли

// Тексты перед секторами и после них
const char *consoleIntro =
	"> Вечер. На телефоне — сообщения от Алины и Егора. Опять про общий проект.\n"
	"> «Мне всё равно. Делайте сами», — напечатал Тимур, выключил экран и уснул.\n"
	"> Проснулся он не дома.\n"
	"> Чёрная пустота. Мигающий курсор. И странное чувство, что курсор — это он сам.\n"
	"Тимур: Эй! Есть кто-нибудь?.. Ладно. Мне и одному нормально.\n"
	"> Ты в параллельном мире. Когда-то он был точно таким же, как твой.\n"
	"> Теперь от него осталась одна командная строка.\n"
	"> Цель: собери 2 байта данных и найди портал «>». Жуки кусаются.";

const char *sectorIntro[SECTORS] = {
	"> Сектор 1. Пустота.",
	"> Сектор 2. Архив. Здесь хранилось всё, что этот мир знал о себе.\n"
	"???: Слышишь меня? Хорошо. Тогда слушай.\n"
	"???: Этот мир не взорвали и не захватили. Всем просто стало всё равно.\n"
	"???: И тогда пришло Обнуление. Оно стирает всё, что стоит на месте.\n"
	"Тимур: А ты кто? И почему я должен тебя слушать?\n"
	"???: Не должен. Наш Тимур тоже никого не слушал.\n"
	"Тимур: Какой ещё «наш Тимур»?..\n"
	"> Цель: собери 3 байта. Когда пойдёт Обнуление — двигайся, не стой.",
	"> Сектор 3. Ядро. Здесь не осталось даже света.\n"
	"Тимур: Эй, голос. Ты тут?\n"
	"???: Тут. Меня зовут Алина.\n"
	"Тимур: Алина?! Погоди. Я же тебе вчера написал, что...\n"
	"Алина: Что тебе всё равно. Я знаю. Только писал ты не мне.\n"
	"Алина: Я — Алина этого мира. Та, что осталась, когда всё остальное стёрли.\n"
	"> Цель: собери 3 байта в темноте. Биты светятся — иди на свет.",
};

// Реплики после каждого собранного байта
const char *byteLines[SECTORS][3] = {
	{ "???: Ты двигаешься. Значит, тебя ещё не стёрло.", "???: Иди к порталу. И не останавливайся — здесь это плохо кончается.", "" },
	{ "???: Неплохо. Теперь у тебя есть рывок. Жми Tab, когда прижмут.", "Тимур: Я бы и сам разобрался.\n???: Конечно. «Сам». Я это уже слышала.", "???: Портал открыт. Дальше темно. Я буду рядом, хочешь ты этого или нет." },
	{ "Алина: Видишь? В темноте проще, когда кто-то говорит, куда идти.", "Тимур: Алина... а что стало с вашим Тимуром?\nАлина: Дойдёшь до портала — расскажу.", "Алина: Портал. Беги. За ним у мира снова появится форма. Кривая, но форма." },
};

const char *consoleOutro =
	"> Восемь байт. Шестьдесят четыре бита — всё, что удалось спасти из мира, которому стало всё равно.\n"
	"> Тимур шагнул в портал — и почувствовал, что у него появляются стороны. Целых четыре.\n"
	"Тимур: Я... квадрат?\n"
	"Алина: Привыкай. Мир вспоминает себя по кусочку. Начал с тебя."
	"\n\n> Восстановление видеодрайвера pixel_gfx v0.1-beta\n"
	"> Графика может выглядеть стрёмно. Мы предупредили.";

enum ConKey
{
	KEY_NONE,
	KEY_GO_UP,
	KEY_GO_DOWN,
	KEY_GO_LEFT,
	KEY_GO_RIGHT,
	KEY_USE_ERASE,
	KEY_USE_DASH,
	KEY_OK,
	KEY_QUIT,
	KEY_OTHER
};

// ---- Работа с консолью (Windows и Linux по-разному) ----

#if defined(_WIN32)
HANDLE conOut = INVALID_HANDLE_VALUE;
HANDLE conIn = INVALID_HANDLE_VALUE;
bool conCreated = false; // консоль открыли мы сами, значит, сами и закроем
bool conColors = false;  // умеет ли консоль цвета
#else
termios conOldMode;
#endif

// Убирает из строки цвета, если консоль их не понимает
std::string noColors(const std::string &text)
{
	std::string result;
	for (size_t i = 0; i < text.size(); i++)
	{
		if (text[i] == '\033')
		{
			while (i < text.size() && !std::isalpha((unsigned char)text[i]))
				i++;
		}
		else
			result += text[i];
	}
	return result;
}

void conWrite(const std::string &text)
{
#if defined(_WIN32)
	std::string out = conColors ? text : noColors(text);
	int length = MultiByteToWideChar(CP_UTF8, 0, out.c_str(), (int)out.size(), nullptr, 0);
	if (length <= 0)
		return;
	std::wstring wide(length, L' ');
	MultiByteToWideChar(CP_UTF8, 0, out.c_str(), (int)out.size(), &wide[0], length);
	DWORD written = 0;
	WriteConsoleW(conOut, wide.c_str(), (DWORD)wide.size(), &written, nullptr);
#else
	std::fwrite(text.c_str(), 1, text.size(), stdout);
	std::fflush(stdout);
#endif
}

// Стереть экран и встать в левый верхний угол
void conClear()
{
#if defined(_WIN32)
	CONSOLE_SCREEN_BUFFER_INFO info;
	GetConsoleScreenBufferInfo(conOut, &info);
	COORD start = { 0, 0 };
	DWORD written = 0;
	DWORD cells = info.dwSize.X * info.dwSize.Y;
	FillConsoleOutputCharacterW(conOut, L' ', cells, start, &written);
	FillConsoleOutputAttribute(conOut, info.wAttributes, cells, start, &written);
	SetConsoleCursorPosition(conOut, start);
#else
	conWrite("\033[2J\033[H");
#endif
}

// Встать в левый верхний угол без стирания, чтобы картинка не мигала
void conHome()
{
#if defined(_WIN32)
	COORD start = { 0, 0 };
	SetConsoleCursorPosition(conOut, start);
#else
	conWrite("\033[H");
#endif
}

void conOpen()
{
#if defined(_WIN32)
	if (GetConsoleWindow() == nullptr)
		conCreated = AllocConsole() != 0;
	conOut = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	conIn = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	SetConsoleTitleW(L"PIXEL OS");

	DWORD mode = 0;
	GetConsoleMode(conOut, &mode);
	conColors = SetConsoleMode(conOut, mode | 0x0004) != 0; // 0x0004 — цвета ANSI

	COORD size = { 100, 300 };
	SetConsoleScreenBufferSize(conOut, size);
	SMALL_RECT window = { 0, 0, 99, 31 };
	SetConsoleWindowInfo(conOut, TRUE, &window);
	FlushConsoleInputBuffer(conIn);
#else
	tcgetattr(STDIN_FILENO, &conOldMode);
	termios raw = conOldMode;
	raw.c_lflag &= ~(ICANON | ECHO); // клавиши приходят сразу и не печатаются
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
	conWrite("\033[?25l"); // спрятать курсор
#endif
	conClear();
}

void conClose()
{
	conClear();
#if defined(_WIN32)
	CloseHandle(conOut);
	CloseHandle(conIn);
	if (conCreated)
		FreeConsole();
#else
	conWrite("\033[?25h");
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &conOldMode);
#endif
}

// Нажатая клавиша или KEY_NONE, если ничего не нажимали. Не ждёт
ConKey conKey()
{
#if defined(_WIN32)
	DWORD count = 0;
	while (GetNumberOfConsoleInputEvents(conIn, &count) && count > 0)
	{
		INPUT_RECORD record;
		DWORD read = 0;
		ReadConsoleInputW(conIn, &record, 1, &read);
		if (record.EventType != KEY_EVENT || !record.Event.KeyEvent.bKeyDown)
			continue;
		// Коды клавиш не зависят от раскладки: WASD работает и на русской
		switch (record.Event.KeyEvent.wVirtualKeyCode)
		{
			case VK_UP: case 'W': return KEY_GO_UP;
			case VK_DOWN: case 'S': return KEY_GO_DOWN;
			case VK_LEFT: case 'A': return KEY_GO_LEFT;
			case VK_RIGHT: case 'D': return KEY_GO_RIGHT;
			case VK_SPACE: return KEY_USE_ERASE;
			case VK_TAB: return KEY_USE_DASH;
			case VK_RETURN: return KEY_OK;
			case VK_ESCAPE: return KEY_QUIT;
			default: return KEY_OTHER;
		}
	}
	return KEY_NONE;
#else
	fd_set set;
	FD_ZERO(&set);
	FD_SET(STDIN_FILENO, &set);
	timeval wait = { 0, 0 };
	if (select(STDIN_FILENO + 1, &set, nullptr, nullptr, &wait) <= 0)
		return KEY_NONE;

	char c = 0;
	if (read(STDIN_FILENO, &c, 1) != 1)
		return KEY_QUIT; // ввод закрыт

	if (c == '\033')
	{
		// Стрелка — это три символа: Esc [ A. Одиночный Esc — выход
		FD_ZERO(&set);
		FD_SET(STDIN_FILENO, &set);
		timeval pause = { 0, 20000 };
		char tail[2] = { 0, 0 };
		if (select(STDIN_FILENO + 1, &set, nullptr, nullptr, &pause) <= 0 || read(STDIN_FILENO, tail, 2) != 2)
			return KEY_QUIT;
		if (tail[1] == 'A') return KEY_GO_UP;
		if (tail[1] == 'B') return KEY_GO_DOWN;
		if (tail[1] == 'C') return KEY_GO_RIGHT;
		if (tail[1] == 'D') return KEY_GO_LEFT;
		return KEY_OTHER;
	}
	if (c == 'w' || c == 'W') return KEY_GO_UP;
	if (c == 's' || c == 'S') return KEY_GO_DOWN;
	if (c == 'a' || c == 'A') return KEY_GO_LEFT;
	if (c == 'd' || c == 'D') return KEY_GO_RIGHT;
	if (c == ' ') return KEY_USE_ERASE;
	if (c == '\t') return KEY_USE_DASH;
	if (c == '\n' || c == '\r') return KEY_OK;
	return KEY_OTHER;
#endif
}

void conSleep(int milliseconds)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

// Выйти из игры прямо из консоли
void conExit()
{
	conClose();
	std::exit(0);
}

// Показать страницу текста и ждать Enter
void conPage(const std::string &text)
{
	conClear();
	conWrite("\n" + text + "\n\n\n[Enter] дальше    [Esc] выход\n");
	while (conKey() != KEY_NONE) // забываем клавиши, нажатые заранее
		;
	while (true)
	{
		ConKey key = conKey();
		if (key == KEY_OK)
			return;
		if (key == KEY_QUIT)
			conExit();
		conSleep(30);
	}
}

// Дополняет строку пробелами до 95 символов, чтобы стереть остатки прошлого кадра.
// Русская буква занимает 2 байта, поэтому считаем символы, а не байты
std::string conLine(const std::string &text)
{
	int length = 0;
	for (char c : text)
	{
		if ((c & 0xC0) != 0x80)
			length++;
	}
	return text + std::string(length < 95 ? 95 - length : 0, ' ') + "\n";
}

// ---- Сама игра в консоли ----

struct ConPoint
{
	int x = 0;
	int y = 0;
};

struct ConBit
{
	ConPoint p;
	char value = '0';
};

bool samePoint(ConPoint a, ConPoint b)
{
	return a.x == b.x && a.y == b.y;
}

bool conWall(int sector, ConPoint p)
{
	if (p.x < 0 || p.x >= CON_W || p.y < 0 || p.y >= CON_H)
		return true;
	return consoleMaps[sector][p.y][p.x] == '#';
}

// Случайная пустая клетка не слишком близко к Тимуру
ConPoint conFreeCell(int sector, ConPoint hero)
{
	while (true)
	{
		ConPoint p;
		p.x = 1 + rand() % (CON_W - 2);
		p.y = 1 + rand() % (CON_H - 2);
		if (consoleMaps[sector][p.y][p.x] == '.' && std::abs(p.x - hero.x) + std::abs(p.y - hero.y) > 8)
			return p;
	}
}

// Пройти один сектор. skills — сколько байт уже собрано за всю игру (от этого зависят навыки)
void conSector(int sector, int &totalBytes)
{
	const int bytesAtStart = totalBytes;

	while (true) // если Тимура стёрли, сектор начинается заново
	{
		totalBytes = bytesAtStart;
		ConPoint hero, portal;
		std::vector<ConPoint> nests, bugs;
		std::vector<ConBit> bits;

		for (int y = 0; y < CON_H; y++)
		{
			for (int x = 0; x < CON_W; x++)
			{
				char c = consoleMaps[sector][y][x];
				ConPoint p;
				p.x = x;
				p.y = y;
				if (c == '@')
					hero = p;
				else if (c == '>')
					portal = p;
				else if (c == '%')
					nests.push_back(p);
			}
		}
		bugs = nests;

		int bytes = 0;
		std::string current; // биты текущего байта
		std::string message = "Собирай биты 0 и 1: просто наступай на них.";
		int light = MAX_LIGHT;
		ConPoint look; // куда смотрит Тимур (для рывка)
		look.x = 1;

		// Таймеры, в секундах
		float bugTimer = 0, spawnTimer = 0, safeTimer = 2, eraseTimer = 0, dashCooldown = 0;
		float wipeTimer = 15, stillTimer = 0;
		int wipeColumn = -1; // где сейчас идёт Обнуление, -1 — его нет
		float wipeStep = 0;
		const float dt = 0.05f;

		conClear();
		while (light > 0)
		{
			bool portalOpen = bytes >= sectorBytes[sector];

			// --- Клавиши ---
			ConKey key = conKey();
			if (key == KEY_QUIT)
				conExit();

			ConPoint move;
			if (key == KEY_GO_UP) move.y = -1;
			if (key == KEY_GO_DOWN) move.y = 1;
			if (key == KEY_GO_LEFT) move.x = -1;
			if (key == KEY_GO_RIGHT) move.x = 1;

			int steps = 0;
			if (move.x != 0 || move.y != 0)
			{
				look = move;
				steps = 1;
			}
			if (key == KEY_USE_DASH && totalBytes >= 3 && dashCooldown <= 0)
			{
				steps = 5; // рывок на 5 клеток сквозь жуков
				dashCooldown = 3;
				safeTimer = std::max(safeTimer, 0.5f);
			}
			if (key == KEY_USE_ERASE && totalBytes >= 1 && eraseTimer <= 0)
			{
				// Backspace стирает жуков вокруг
				for (size_t i = 0; i < bugs.size();)
				{
					if (std::abs(bugs[i].x - hero.x) <= 2 && std::abs(bugs[i].y - hero.y) <= 2)
						bugs.erase(bugs.begin() + i);
					else
						i++;
				}
				eraseTimer = 3;
			}

			for (int i = 0; i < steps; i++)
			{
				ConPoint next = hero;
				next.x += look.x;
				next.y += look.y;
				if (conWall(sector, next))
					break;
				hero = next;
				stillTimer = 0;

				// Портал засчитываем сразу на каждом шаге, чтобы рывок не проскочил его насквозь
				if (portalOpen && samePoint(hero, portal))
					return;

				for (size_t b = 0; b < bits.size(); b++)
				{
					if (!samePoint(bits[b].p, hero) || bytes >= sectorBytes[sector])
						continue;
					current += bits[b].value;
					bits.erase(bits.begin() + b);
					if (current.size() == 8)
					{
						current.clear();
						message = byteLines[sector][bytes];
						bytes++;
						totalBytes++;
						if (totalBytes == 1)
							message += "\nОткрыт навык Backspace: [Пробел] стирает жуков вокруг.";
						if (totalBytes == 3)
							message += "\nОткрыт навык Tab: рывок на 5 клеток сквозь жуков.";
					}
					break;
				}
			}

			// --- Жуки ---
			bugTimer += dt;
			if (bugTimer >= sectorBugStep[sector])
			{
				bugTimer = 0;
				for (ConPoint &bug : bugs)
				{
					ConPoint next = bug;
					bool isNear = std::abs(hero.x - bug.x) + std::abs(hero.y - bug.y) < 16;
					if (isNear && rand() % 4 != 0) // чаще всего ползут к Тимуру
					{
						if (std::abs(hero.x - bug.x) > std::abs(hero.y - bug.y))
							next.x += hero.x > bug.x ? 1 : -1;
						else
							next.y += hero.y > bug.y ? 1 : -1;
					}
					else
					{
						int side = rand() % 4;
						next.x += side == 0 ? 1 : (side == 1 ? -1 : 0);
						next.y += side == 2 ? 1 : (side == 3 ? -1 : 0);
					}
					if (!conWall(sector, next))
						bug = next;
				}
			}
			for (size_t i = 0; i < bugs.size(); i++)
			{
				if (samePoint(bugs[i], hero) && safeTimer <= 0)
				{
					bugs.erase(bugs.begin() + i);
					light--;
					safeTimer = 1.5f;
					message = "Жук укусил! Яркость упала.";
					break;
				}
			}

			// Из гнёзд выползают новые жуки
			spawnTimer += dt;
			if (spawnTimer >= 5)
			{
				spawnTimer = 0;
				ConPoint nest = nests[rand() % nests.size()];
				if (bugs.size() < nests.size() && std::abs(nest.x - hero.x) + std::abs(nest.y - hero.y) > 6)
					bugs.push_back(nest);
			}

			// Новые биты
			while (!portalOpen && (int)bits.size() < BITS_ON_MAP)
			{
				ConBit bit;
				bit.p = conFreeCell(sector, hero);
				bit.value = rand() % 2 ? '1' : '0';
				bits.push_back(bit);
			}

			// --- Обнуление: полоса идёт по карте, и кто стоит на месте, того стирает ---
			if (sectorWipe[sector])
			{
				if (wipeColumn < 0)
				{
					wipeTimer -= dt;
					if (wipeTimer <= 0)
					{
						wipeColumn = 0;
						stillTimer = 0;
					}
				}
				else
				{
					stillTimer += dt;
					wipeStep += dt;
					if (wipeStep >= 0.1f)
					{
						wipeStep = 0;
						wipeColumn++;
					}
					if (stillTimer >= 0.8f)
					{
						stillTimer = 0;
						light--;
						message = "Обнуление стирает то, что стоит на месте. Двигайся!";
					}
					if (wipeColumn >= CON_W)
					{
						wipeColumn = -1;
						wipeTimer = 15;
					}
				}
			}

			safeTimer -= dt;
			eraseTimer -= dt;
			dashCooldown -= dt;

			// --- Рисуем кадр ---
			std::string frame = "PIXEL OS v0.0.1 | СЕКТОР " + std::to_string(sector + 1) + "\n";
			for (int y = 0; y < CON_H; y++)
			{
				for (int x = 0; x < CON_W; x++)
				{
					ConPoint p;
					p.x = x;
					p.y = y;
					bool seen = !sectorDark[sector] ||
					            (std::abs(x - hero.x) <= 8 && std::abs(y - hero.y) <= 4);
					std::string cell = " ";
					if (seen)
						cell = conWall(sector, p) ? "#" : ".";
					if (x == wipeColumn && !conWall(sector, p))
						cell = "\033[97m|\033[0m";
					if (samePoint(p, portal) && (seen || portalOpen))
						cell = portalOpen ? "\033[96m>\033[0m" : "\033[90m>\033[0m";
					for (const ConBit &bit : bits) // биты светятся и в темноте
					{
						if (samePoint(p, bit.p))
							cell = std::string("\033[92m") + bit.value + "\033[0m";
					}
					for (const ConPoint &bug : bugs)
					{
						if (seen && samePoint(p, bug))
							cell = "\033[91m%\033[0m";
					}
					if (samePoint(p, hero))
						cell = "\033[93m@\033[0m";
					frame += cell;
				}
				frame += "\n";
			}

			frame += conLine("Яркость: " + std::string(std::max(light, 0), '*') + "   Байты: " + std::to_string(bytes) +
			                 "/" + std::to_string(sectorBytes[sector]) + "   Текущий байт: " + current +
			                 std::string(8 - current.size(), '_'));
			frame += conLine(bytes >= sectorBytes[sector] ? "ЦЕЛЬ: беги к порталу >" : "ЦЕЛЬ: собери биты");
			if (!sectorWipe[sector])
				frame += conLine("");
			else if (wipeColumn < 0)
				frame += conLine("ОБНУЛЕНИЕ ЧЕРЕЗ " + std::to_string((int)wipeTimer + 1));
			else
				frame += conLine("ИДЁТ ОБНУЛЕНИЕ! Не стой!");
			std::string help = "Стрелки/WASD - ходить";
			if (totalBytes >= 1)
				help += "  Пробел - стереть";
			if (totalBytes >= 3)
				help += "  Tab - рывок";
			frame += conLine(help + "  Esc - выход");
			frame += conLine("");

			// Реплика занимает до трёх строк
			std::string line;
			int lines = 0;
			for (char c : message + "\n")
			{
				if (c != '\n')
				{
					line += c;
					continue;
				}
				frame += conLine(line);
				line.clear();
				lines++;
			}
			for (; lines < 3; lines++)
				frame += conLine("");

			conHome();
			conWrite(frame);
			conSleep((int)(dt * 1000));
		}

		conPage("> Тимура стёрли.\n> Но пока кому-то не всё равно, можно начать сектор заново.");
	}
}

void runConsoleStage()
{
	conOpen();
	conPage(consoleIntro);

	int totalBytes = 0;
	for (int sector = 0; sector < SECTORS; sector++)
	{
		conPage(sectorIntro[sector]);
		conSector(sector, totalBytes);
	}

	conPage(consoleOutro);
	conClose();
}

#endif

nctl::UniquePtr<nc::IAppEventHandler> createAppEventHandler()
{
	return nctl::makeUnique<MyEventHandler>();
}

void MyEventHandler::onPreInit(nc::AppConfiguration &config)
{
#if defined(__ANDROID__)
	config.dataPath() = "asset::";
#elif defined(__EMSCRIPTEN__)
	config.dataPath() = "/";
#else
	#ifdef NCPROJECT_DEFAULT_DATA_DIR
	config.dataPath() = NCPROJECT_DEFAULT_DATA_DIR;
	#else
	config.dataPath() = "data/";
	#endif
#endif

	config.window.title = "Из пикселя в люди";
	config.window.iconFilename = "icon48.png";
	config.window.resolution.set(SCREEN_W * SCALE, SCREEN_H * SCALE);

	// 1 этап: сначала играем в консоли, потом откроется окно игры
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
	runConsoleStage();
#endif
}

void MyEventHandler::onInit()
{
	nc::SceneNode &root = nc::theApplication().rootNode();

	// Шрифт с русскими буквами (обычные шрифты nCine только английские).
	// Картинку шрифта грузим сами: иначе шрифт не грузится, если в пути к игре есть русские буквы
	nc::Texture *fontTexture = loadTexture("pixel_font.png");
	font = std::make_unique<nc::Font>(nc::fs::joinPath(nc::fs::dataPath(), "pixel_font.fnt").data(), fontTexture);

	loadTextures();

	// Звуки и музыка
	jumpSound = loadSound("sounds/jump.ogg");
	pixelSound = loadSound("sounds/pixel.ogg");
	hurtSound = loadSound("sounds/hurt.ogg");
	stompSound = loadSound("sounds/stomp.ogg");
	dashSound = loadSound("sounds/dash.ogg");
	checkpointSound = loadSound("sounds/checkpoint.ogg");
	friendSound = loadSound("sounds/friend.ogg");
	finishSound = loadSound("sounds/finish.ogg");
	music = std::make_unique<nc::AudioStreamPlayer>(nc::fs::joinPath(nc::fs::dataPath(), "sounds/music.ogg").data());
	music->setLooping(true); // играет по кругу
	music->setGain(0.5f);    // потише, чтобы не заглушала звуки

	// Текст на чёрном экране: вступление, концовка и титры
	pageText = std::make_unique<nc::TextNode>(&root, font.get());
	pageText->setScale(2);
	pageText->setAlignment(nc::TextNode::Alignment::CENTER);
	pageText->setPosition(SCREEN_W * SCALE / 2, SCREEN_H * SCALE / 2);

	// Фон на весь экран, он не двигается
	background = addSprite(&root, backgrounds[0], SCREEN_W * SCALE / 2, SCREEN_H * SCALE / 2);
	background->setScale(SCALE);

	// Всё, что на уровне, лежит внутри world. Его увеличиваем в 3 раза и двигаем как камеру
	world = std::make_unique<nc::SceneNode>(&root);
	world->setScale(SCALE);
	world->setLayer(1);

	// Тимур, след от рывка и друзья, которые идут следом. Они нужны на всех уровнях
	alinaFollower = addSprite(world.get(), loadTexture("alina_follower.png"), 0, 0);
	alinaFollower->setLayer(2);
	alinaFollower->setEnabled(false);
	egorFollower = addSprite(world.get(), loadTexture("egor_follower.png"), 0, 0);
	egorFollower->setLayer(2);
	egorFollower->setEnabled(false);
	dashTrail = addSprite(world.get(), loadTexture("timur_dash_trail.png"), 0, 0);
	dashTrail->setLayer(2);
	dashTrail->setEnabled(false);
	hero = addSprite(world.get(), heroRight, 0, 0);
	hero->setLayer(3); // Тимур рисуется поверх всего на уровне

	// Шутка: как будто игру записали на старую программу
	watermark = addSprite(&root, loadTexture("hypercam_watermark.png"), 6 + 115 * SCALE / 2.0f, SCREEN_H * SCALE - 6 - 15);
	watermark->setScale(SCALE);
	watermark->setLayer(4);

	hudText = std::make_unique<nc::TextNode>(&root, font.get());
	hudText->setScale(2);
	hudText->setColor(0, 0, 0, 255);
	hudText->setAnchorPoint(nc::DrawableNode::AnchorTopLeft);
	hudText->setPosition(8, SCREEN_H * SCALE - 42);
	hudText->setLayer(4);

	messageText = std::make_unique<nc::TextNode>(&root, font.get());
	messageText->setScale(2);
	messageText->setColor(0, 0, 0, 255);
	messageText->setAlignment(nc::TextNode::Alignment::CENTER);
	messageText->setPosition(SCREEN_W * SCALE / 2, SCREEN_H * SCALE - 150);
	messageText->setLayer(4);

	// Начинаем со вступления, игру пока не показываем
	showGame(false);
	screen = INTRO;
	pages = introPages;
	pageCount = INTRO_PAGES;
	page = 0;
	showPage();
}

void MyEventHandler::onFrameStart()
{
	if (screen != GAME)
		return;

	float dt = nc::theApplication().frameTime();
	if (dt > 1.0f / 30) // если игра подвисла, чтобы Тимур не пролетел сквозь стену
		dt = 1.0f / 30;
	time += dt;

	if (!levelDone)
	{
		updateHero(dt);
		updateThings(dt);
	}
	updateFriends(dt);

	// Камера: Тимур посередине экрана, но за края уровня не заезжаем
	float cameraX = heroX - SCREEN_W / 2;
	if (cameraX < 0)
		cameraX = 0;
	if (cameraX > levelW * TILE - SCREEN_W)
		cameraX = levelW * TILE - SCREEN_W;
	world->setPosition(-std::round(cameraX) * SCALE, 0);

	std::string hud = "Уровень " + std::to_string(levelNumber) + "   Пиксели: " + std::to_string(pixels) + "/" +
	                  std::to_string(pixelsTotal) + "   Смерти: " + std::to_string(deaths);
	hudText->setString(hud.c_str());

	if (messageTimer > 0)
	{
		messageTimer -= dt;
		if (messageTimer <= 0)
			messageText->setEnabled(false);
	}
}

void MyEventHandler::onKeyPressed(const nc::KeyboardEvent &event)
{
	if (event.sym == nc::KeySym::ESCAPE)
	{
		nc::theApplication().quit();
		return;
	}

	// M — выключить или включить музыку
	if (event.sym == nc::KeySym::M)
	{
		if (music->isPlaying())
			music->pause();
		else if (screen == GAME)
			music->play();
		return;
	}

	// Вступление и концовка: листаем страницы
	if (screen == INTRO || screen == OUTRO)
	{
		if (event.sym == nc::KeySym::RETURN || event.sym == nc::KeySym::SPACE)
			nextPage();
		return;
	}

	// Конец: тут только Esc
	if (screen == THE_END)
		return;

	// Уровень пройден: Enter — дальше
	if (levelDone)
	{
		if (event.sym == nc::KeySym::RETURN)
		{
			if (levelNumber == 1)
				startLevel(2);
			else
			{
				screen = OUTRO;
				pages = outroPages;
				pageCount = OUTRO_PAGES;
				page = 0;
				music->stop();
				showGame(false);
				showPage();
			}
		}
		return;
	}

	bool jumpKey = event.sym == nc::KeySym::SPACE || event.sym == nc::KeySym::UP || event.sym == nc::KeySym::W;
	if (jumpKey)
	{
		if (onGround)
		{
			speedY = JUMP_SPEED;
			playSound(jumpSound);
		}
		else if (canDoubleJump && !usedDoubleJump)
		{
			speedY = JUMP_SPEED;
			usedDoubleJump = true;
			playSound(jumpSound);
		}
	}

	bool dashKey = event.sym == nc::KeySym::LSHIFT || event.sym == nc::KeySym::RSHIFT || event.sym == nc::KeySym::X;
	if (dashKey && canDash && !usedDash)
	{
		dashTimer = DASH_TIME;
		usedDash = true;
		playSound(dashSound);
	}
}

nc::Texture *MyEventHandler::loadTexture(const char *fileName)
{
	textures.push_back(std::make_unique<nc::Texture>(nc::fs::joinPath(nc::fs::dataPath(), fileName).data()));
	nc::Texture *texture = textures.back().get();
	texture->setMagFiltering(nc::Texture::Filtering::NEAREST); // чтобы пиксели не размывались
	return texture;
}

nc::Sprite *MyEventHandler::addSprite(nc::SceneNode *parent, nc::Texture *texture, float x, float y)
{
	sprites.push_back(std::make_unique<nc::Sprite>(parent, texture, x, y));
	return sprites.back().get();
}

nc::AudioBufferPlayer *MyEventHandler::loadSound(const char *fileName)
{
	soundBuffers.push_back(std::make_unique<nc::AudioBuffer>(nc::fs::joinPath(nc::fs::dataPath(), fileName).data()));
	soundPlayers.push_back(std::make_unique<nc::AudioBufferPlayer>(soundBuffers.back().get()));
	return soundPlayers.back().get();
}

void MyEventHandler::playSound(nc::AudioBufferPlayer *sound)
{
	// Если этот звук ещё играет, начинаем его сначала
	sound->stop();
	sound->play();
}

nc::Sprite *MyEventHandler::addLevelSprite(nc::Texture *texture, float x, float y)
{
	levelSprites.push_back(std::make_unique<nc::Sprite>(world.get(), texture, x, y));
	return levelSprites.back().get();
}

void MyEventHandler::loadTextures()
{
	backgrounds[0] = loadTexture("full_level_1.png");
	backgrounds[1] = loadTexture("full_level_2.png");
	// У блоков по 9 вариантов, чтобы земля была кривая, как в Paint
	for (int i = 0; i < 9; i++)
	{
		std::string number = std::to_string(i + 1);
		grass[i] = loadTexture(("grass_" + number + ".png").c_str());
		ground[i] = loadTexture(("ground_" + number + ".png").c_str());
	}
	spikesTexture = loadTexture("spikes.png");
	pixelTexture = loadTexture("pixel.png");
	checkpointOff = loadTexture("checkpoint_off.png");
	checkpointOn = loadTexture("checkpoint_on.png");
	alinaTexture = loadTexture("alina.png");
	alinaLabel = loadTexture("label_alina.png");
	egorTexture = loadTexture("egor.png");
	egorLabel = loadTexture("label_egor.png");
	flagTexture = loadTexture("finish_flag.png");
	flagLabel = loadTexture("finish_label.png");
	bugTextures[0] = loadTexture("bug_right_1.png");
	bugTextures[1] = loadTexture("bug_right_2.png");
	bugTextures[2] = loadTexture("bug_left_1.png");
	bugTextures[3] = loadTexture("bug_left_2.png");
	heroLeft = loadTexture("timur_left.png");
	heroRight = loadTexture("timur_right.png");
}

void MyEventHandler::buildLevel()
{
	for (int row = 0; row < LEVEL_H; row++)
	{
		for (int col = 0; col < levelW; col++)
		{
			char c = level[row][col];
			// В nCine ось Y смотрит вверх, а карта написана сверху вниз, поэтому переворачиваем.
			// x, y — левый нижний угол клетки
			float x = col * TILE;
			float y = (LEVEL_H - 1 - row) * TILE;

			if (c == '#')
			{
				bool top = (row == 0 || level[row - 1][col] != '#'); // сверху пусто — значит трава
				if (top)
					addLevelSprite(grass[rand() % 9], x + 5, y + 5);
				else
					addLevelSprite(ground[rand() % 9], x + 5, y + 5);
			}
			else if (c == '^')
				addLevelSprite(spikesTexture, x + 5, y + 5);
			else if (c == 'P')
			{
				startX = x + 5;
				startY = y + HALF;
			}
			else if (c != '.')
			{
				Thing thing;
				thing.type = c;
				thing.x = x + 5;
				if (c == '*')
				{
					thing.y = y + 5;
					thing.sprite = addLevelSprite(pixelTexture, thing.x, thing.y);
					pixelsTotal++;
				}
				else if (c == 'x')
				{
					thing.y = y + 4;
					thing.sprite = addLevelSprite(bugTextures[0], thing.x, thing.y);
				}
				else if (c == 'C')
				{
					thing.y = y + 10;
					thing.sprite = addLevelSprite(checkpointOff, thing.x, thing.y);
				}
				else if (c == 'A')
				{
					thing.y = y + 3.5f;
					thing.sprite = addLevelSprite(alinaTexture, x + 5.5f, thing.y);
					thing.label = addLevelSprite(alinaLabel, x + 5.5f, y + 15);
				}
				else if (c == 'E')
				{
					thing.y = y + 3.5f;
					thing.sprite = addLevelSprite(egorTexture, x + 5.5f, thing.y);
					thing.label = addLevelSprite(egorLabel, x + 5, y + 15);
				}
				else if (c == 'F')
				{
					thing.y = y + 13;
					thing.sprite = addLevelSprite(flagTexture, thing.x, thing.y);
					thing.label = addLevelSprite(flagLabel, x + 5.5f, y + 33);
				}
				things.push_back(thing);
			}
		}
	}
}

void MyEventHandler::startLevel(int number)
{
	levelNumber = number;
	if (number == 1)
		level = level1;
	else
		level = level2;
	levelW = (int)strlen(level[0]);
	background->setTexture(backgrounds[number - 1]);

	// Убираем всё со старого уровня и строим новый
	levelSprites.clear();
	things.clear();
	pixels = 0;
	pixelsTotal = 0;
	levelDone = false;
	buildLevel();

	heroX = startX;
	heroY = startY;
	speedX = 0;
	speedY = 0;
	dashTimer = 0;
	alinaX = heroX - 12;
	alinaY = heroY - 1;
	egorX = heroX - 22;
	egorY = heroY - 1;

	if (number == 1)
		showMessage("Стрелки или A/D - идти, пробел - прыжок", 4);
	else
		showMessage("Мир становится всё серее.\nАлина: Обнуление близко. Надо найти Егора!", 5);
}

void MyEventHandler::showGame(bool visible)
{
	pageText->setEnabled(!visible);
	background->setEnabled(visible);
	world->setEnabled(visible);
	watermark->setEnabled(visible);
	hudText->setEnabled(visible);
	messageText->setEnabled(false);
	messageTimer = 0;
}

void MyEventHandler::showPage()
{
	std::string text = pages[page];
	text += "\n\n\n\n[Enter] дальше";
	pageText->setString(text.c_str());
}

void MyEventHandler::nextPage()
{
	page++;
	if (page < pageCount)
	{
		showPage();
		return;
	}

	// Страницы кончились
	if (screen == INTRO)
	{
		screen = GAME;
		showGame(true);
		startLevel(1);
		music->play();
	}
	else
		theEnd();
}

void MyEventHandler::theEnd()
{
	screen = THE_END;
	pageText->setString("КОНЕЦ\n\nИз пикселя в люди\n\nИгру сделали: Тимур, Алина, Егор\nСпасибо, что играли!\n\n\n[Esc] выход");
}

void MyEventHandler::showMessage(const char *text, float seconds)
{
	messageText->setString(text);
	messageText->setEnabled(true);
	messageTimer = seconds;
}

void MyEventHandler::updateHero(float dt)
{
	const nc::KeyboardState &keys = nc::theApplication().inputManager().keyboardState();

	if (dashTimer > 0)
	{
		// Рывок: летим быстро вперёд и не падаем
		dashTimer -= dt;
		speedX = lookRight ? DASH_SPEED : -DASH_SPEED;
		speedY = 0;
	}
	else
	{
		speedX = 0;
		if (keys.isKeyDown(nc::KeySym::LEFT) || keys.isKeyDown(nc::KeySym::A))
		{
			speedX = -WALK_SPEED;
			lookRight = false;
		}
		if (keys.isKeyDown(nc::KeySym::RIGHT) || keys.isKeyDown(nc::KeySym::D))
		{
			speedX = WALK_SPEED;
			lookRight = true;
		}

		// Гравитация
		speedY -= GRAVITY * dt;
		if (speedY < -300)
			speedY = -300;
	}

	// Двигаем по X. Если залезли в стену — ставим вплотную к ней
	heroX += speedX * dt;
	if (heroInWall())
	{
		if (speedX > 0)
			heroX = std::floor((heroX + HALF) / TILE) * TILE - HALF - 0.01f;
		else
			heroX = std::floor((heroX - HALF) / TILE) * TILE + TILE + HALF + 0.01f;
	}

	// Двигаем по Y
	heroY += speedY * dt;
	onGround = false;
	if (heroInWall())
	{
		if (speedY < 0) // упали на блок
		{
			heroY = std::floor((heroY - HALF) / TILE) * TILE + TILE + HALF;
			onGround = true;
			usedDoubleJump = false;
			usedDash = false;
		}
		else // ударились головой
			heroY = std::floor((heroY + HALF) / TILE) * TILE - HALF - 0.01f;
		speedY = 0;
	}

	// Шипы или упал в яму
	if (tileAt(heroX, heroY - 2) == '^' || heroY < -20)
		die();

	if (lookRight)
		hero->setTexture(heroRight);
	else
		hero->setTexture(heroLeft);
	hero->setPosition(std::round(heroX), std::round(heroY));

	// След от рывка за спиной
	dashTrail->setEnabled(dashTimer > 0);
	if (lookRight)
		dashTrail->setPosition(std::round(heroX) - 7, std::round(heroY) + 0.5f);
	else
		dashTrail->setPosition(std::round(heroX) + 7, std::round(heroY) + 0.5f);
}

void MyEventHandler::updateThings(float dt)
{
	for (Thing &t : things)
	{
		if (!t.active)
			continue;

		float dx = std::abs(heroX - t.x);
		float dy = std::abs(heroY - t.y);

		if (t.type == '*' && dx < 6 && dy < 6)
		{
			t.active = false;
			t.sprite->setEnabled(false);
			pixels++;
			playSound(pixelSound);
		}
		else if (t.type == 'x')
		{
			// Жук ходит туда-сюда, разворачивается у стены и у края ямы
			t.x += t.dir * BUG_SPEED * dt;
			float front = t.x + t.dir * 5;
			if (isWall(front, t.y) || !isWall(front, t.y - 6))
				t.dir = -t.dir;

			int frame = (int)(time * 5) % 2;
			if (t.dir > 0)
				t.sprite->setTexture(bugTextures[0 + frame]);
			else
				t.sprite->setTexture(bugTextures[2 + frame]);
			t.sprite->setPosition(std::round(t.x), t.y);

			if (dx < 7 && dy < 7)
			{
				if (speedY < 0 && heroY > t.y + 3) // прыгнули сверху — раздавили
				{
					t.active = false;
					t.sprite->setEnabled(false);
					speedY = JUMP_SPEED * 0.6f;
					playSound(stompSound);
				}
				else
					die();
			}
		}
		else if (t.type == 'C' && dx < 8 && dy < 14)
		{
			t.active = false;
			t.sprite->setTexture(checkpointOn);
			startX = t.x;
			startY = t.y - 10 + HALF;
			playSound(checkpointSound);
		}
		else if (t.type == 'A' && dx < 25 && dy < 20)
		{
			// Алина учит двойному прыжку и идёт с Тимуром
			t.active = false;
			t.sprite->setEnabled(false);
			t.label->setEnabled(false);
			canDoubleJump = true;
			alinaWithUs = true;
			alinaX = t.x;
			alinaY = t.y;
			alinaFollower->setEnabled(true);
			playSound(friendSound);
			showMessage("Алина: Тимур?! Тебя тоже сюда затянуло?\n"
			            "Тимур: Отстань, я сам выберусь.\n"
			            "Алина: Сам ты на эту стену не залезешь.\n"
			            "Прыгай, а в воздухе прыгни ещё раз!", 8);
		}
		else if (t.type == 'E' && dx < 25 && dy < 20)
		{
			// Егор учит рывку и тоже идёт с Тимуром
			t.active = false;
			t.sprite->setEnabled(false);
			t.label->setEnabled(false);
			canDash = true;
			egorWithUs = true;
			egorX = t.x;
			egorY = t.y;
			egorFollower->setEnabled(true);
			playSound(friendSound);
			showMessage("Егор: Тимур? Я думал, тебе всё равно.\n"
			            "Тимур: Было. Помоги, а? Нам за Разлом.\n"
			            "Егор: Вот это другое дело! Держи рывок:\n"
			            "прыгни и жми Shift. Не потом, а сейчас!", 9);
		}
		else if (t.type == 'F' && heroX > t.x - 5) // дошёл до флага (даже если перепрыгнул его)
		{
			t.active = false;
			finishLevel();
		}
	}
}

void MyEventHandler::updateFriends(float dt)
{
	// Друзья идут за спиной у Тимура и чуть отстают
	float back = lookRight ? -1.0f : 1.0f;
	if (alinaWithUs)
	{
		alinaX += (heroX + back * 12 - alinaX) * 5 * dt;
		alinaY += (heroY - 1 - alinaY) * 5 * dt;
		alinaFollower->setPosition(std::round(alinaX), std::round(alinaY));
	}
	if (egorWithUs)
	{
		egorX += (heroX + back * 22 - egorX) * 5 * dt;
		egorY += (heroY - 1 - egorY) * 5 * dt;
		egorFollower->setPosition(std::round(egorX), std::round(egorY));
	}
}

void MyEventHandler::finishLevel()
{
	levelDone = true;
	dashTimer = 0;
	playSound(finishSound);
	dashTrail->setEnabled(false);

	std::string text;
	if (levelNumber == 1)
		text = "Тимур: ...Спасибо, Алина.\nАлина: Ого, он умеет говорить «спасибо»!\n\n";
	else
		text = "Егор: Видишь? Вместе — получилось.\n\n";
	text += "Уровень " + std::to_string(levelNumber) + " пройден! Пиксели: " + std::to_string(pixels) + " из " +
	        std::to_string(pixelsTotal) + "\n\n[Enter] дальше";
	showMessage(text.c_str(), 100000);
}

void MyEventHandler::die()
{
	deaths++;
	playSound(hurtSound);
	heroX = startX;
	heroY = startY;
	speedX = 0;
	speedY = 0;
	dashTimer = 0;
}

char MyEventHandler::tileAt(float x, float y)
{
	int col = (int)std::floor(x / TILE);
	int row = LEVEL_H - 1 - (int)std::floor(y / TILE);
	if (col < 0 || col >= levelW)
		return '#'; // по бокам уровня невидимая стена
	if (row < 0 || row >= LEVEL_H)
		return '.'; // сверху и снизу пусто
	return level[row][col];
}

bool MyEventHandler::isWall(float x, float y)
{
	return tileAt(x, y) == '#';
}

bool MyEventHandler::heroInWall()
{
	// Проверяем 4 угла Тимура
	return isWall(heroX - HALF, heroY - HALF) || isWall(heroX + HALF, heroY - HALF) ||
	       isWall(heroX - HALF, heroY + HALF) || isWall(heroX + HALF, heroY + HALF);
}
