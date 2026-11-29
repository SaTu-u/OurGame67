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
