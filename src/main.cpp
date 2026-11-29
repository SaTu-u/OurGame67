#include "main.h"

#include <ncine/Application.h>
#include <ncine/AppConfiguration.h>
#include <ncine/FileSystem.h>
#include <ncine/IInputManager.h>
#include <ncine/InputEvents.h>

#include <cmath>
#include <cstdlib>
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

// Текст перед игрой. Enter — следующая страница
const int INTRO_PAGES = 4;
const char *introPages[INTRO_PAGES] = {
	"Тимур сказал друзьям: «Мне всё равно».\n\nИ проснулся в другом мире.",
	"Этот мир был копией нашего.\nТот же город, те же люди.\nСвои Алина и Егор.\n\nНо однажды здесь всем стало всё равно.",
	"То, чего никто не замечает,\nзабирает Обнуление.\n\nОно стёрло небо, цвета и форму вещей.\nОстался кривой мир,\nбудто нарисованный в Paint.",
	"Где-то здесь Алина. Найди её.\n\nСобирай пиксели: из них этот мир\nсобирает себя обратно.",
};

// Карта уровня, строки сверху вниз.
// # блок  ^ шипы  P старт  * пиксель  x жук  C чекпоинт  A Алина  F финиш
const int LEVEL_W = 110;
const int LEVEL_H = 18;
const char *level[LEVEL_H] = {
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

	// Шрифт с русскими буквами (обычные шрифты nCine только английские)
	font = std::make_unique<nc::Font>(nc::fs::joinPath(nc::fs::dataPath(), "pixel_font.fnt").data());
	font->texture()->setMagFiltering(nc::Texture::Filtering::NEAREST);

	introText = std::make_unique<nc::TextNode>(&root, font.get());
	introText->setScale(2);
	introText->setAlignment(nc::TextNode::Alignment::CENTER);
	introText->setPosition(SCREEN_W * SCALE / 2, SCREEN_H * SCALE / 2);
	showIntroPage();

	// Фон на весь экран, он не двигается
	background = addSprite(&root, loadTexture("full_level_1.png"), SCREEN_W * SCALE / 2, SCREEN_H * SCALE / 2);
	background->setScale(SCALE);

	// Всё, что на уровне, лежит внутри world. Его увеличиваем в 3 раза и двигаем как камеру
	world = std::make_unique<nc::SceneNode>(&root);
	world->setScale(SCALE);
	world->setLayer(1);
	buildLevel();

	// Шутка: как будто игру записали на старую программу
	watermark = addSprite(&root, loadTexture("hypercam_watermark.png"), 6 + 115 * SCALE / 2.0f, SCREEN_H * SCALE - 6 - 15);
	watermark->setScale(SCALE);
	watermark->setLayer(3);

	hudText = std::make_unique<nc::TextNode>(&root, font.get());
	hudText->setScale(2);
	hudText->setColor(0, 0, 0, 255);
	hudText->setAnchorPoint(nc::DrawableNode::AnchorTopLeft);
	hudText->setPosition(8, SCREEN_H * SCALE - 42);
	hudText->setLayer(3);

	messageText = std::make_unique<nc::TextNode>(&root, font.get());
	messageText->setScale(2);
	messageText->setColor(0, 0, 0, 255);
	messageText->setAlignment(nc::TextNode::Alignment::CENTER);
	messageText->setPosition(SCREEN_W * SCALE / 2, SCREEN_H * SCALE - 150);
	messageText->setLayer(3);

	// Пока идёт вступление, игру не показываем
	background->setEnabled(false);
	world->setEnabled(false);
	watermark->setEnabled(false);
	hudText->setEnabled(false);
	messageText->setEnabled(false);

	// Звуки
	jumpSound = loadSound("sounds/jump.ogg");
	pixelSound = loadSound("sounds/pixel.ogg");
	hurtSound = loadSound("sounds/hurt.ogg");
	stompSound = loadSound("sounds/stomp.ogg");
	checkpointSound = loadSound("sounds/checkpoint.ogg");
	friendSound = loadSound("sounds/friend.ogg");
	finishSound = loadSound("sounds/finish.ogg");

	// Фоновая музыка. Играет по кругу, начнётся вместе с уровнем
	music = std::make_unique<nc::AudioStreamPlayer>(nc::fs::joinPath(nc::fs::dataPath(), "sounds/music.ogg").data());
	music->setLooping(true);
	music->setGain(0.5f); // громкость: 0 — тишина, 1 — полная
}

void MyEventHandler::onFrameStart()
{
	if (inIntro)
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

	// Камера: Тимур посередине экрана, но за края уровня не заезжаем
	float cameraX = heroX - SCREEN_W / 2;
	if (cameraX < 0)
		cameraX = 0;
	if (cameraX > LEVEL_W * TILE - SCREEN_W)
		cameraX = LEVEL_W * TILE - SCREEN_W;
	world->setPosition(-std::round(cameraX) * SCALE, 0);

	std::string hud = "Пиксели: " + std::to_string(pixels) + "/" + std::to_string(pixelsTotal) +
	                  "   Смерти: " + std::to_string(deaths);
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
		else if (!inIntro)
			music->play();
		return;
	}

	if (inIntro)
	{
		if (event.sym == nc::KeySym::RETURN || event.sym == nc::KeySym::SPACE)
		{
			introPage++;
			if (introPage < INTRO_PAGES)
				showIntroPage();
			else
				startGame();
		}
		return;
	}

	bool jumpKey = event.sym == nc::KeySym::SPACE || event.sym == nc::KeySym::UP || event.sym == nc::KeySym::W;
	if (jumpKey && !levelDone)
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
}

nc::Texture *MyEventHandler::loadTexture(const char *fileName)
{
	textures.push_back(std::make_unique<nc::Texture>(nc::fs::joinPath(nc::fs::dataPath(), fileName).data()));
	nc::Texture *texture = textures.back().get();
	texture->setMagFiltering(nc::Texture::Filtering::NEAREST); // чтобы пиксели не размывались
	return texture;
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

nc::Sprite *MyEventHandler::addSprite(nc::SceneNode *parent, nc::Texture *texture, float x, float y)
{
	sprites.push_back(std::make_unique<nc::Sprite>(parent, texture, x, y));
	return sprites.back().get();
}

void MyEventHandler::buildLevel()
{
	// У блоков по 9 вариантов, чтобы земля была кривая, как в Paint
	nc::Texture *grass[9];
	nc::Texture *ground[9];
	for (int i = 0; i < 9; i++)
	{
		std::string number = std::to_string(i + 1);
		grass[i] = loadTexture(("grass_" + number + ".png").c_str());
		ground[i] = loadTexture(("ground_" + number + ".png").c_str());
	}
	nc::Texture *spikes = loadTexture("spikes.png");
	nc::Texture *pixel = loadTexture("pixel.png");
	nc::Texture *checkpointOff = loadTexture("checkpoint_off.png");
	checkpointOn = loadTexture("checkpoint_on.png");
	nc::Texture *alina = loadTexture("alina.png");
	nc::Texture *alinaLabel = loadTexture("label_alina.png");
	nc::Texture *flag = loadTexture("finish_flag.png");
	nc::Texture *flagLabel = loadTexture("finish_label.png");
	bugTextures[0] = loadTexture("bug_right_1.png");
	bugTextures[1] = loadTexture("bug_right_2.png");
	bugTextures[2] = loadTexture("bug_left_1.png");
	bugTextures[3] = loadTexture("bug_left_2.png");
	heroLeft = loadTexture("timur_left.png");
	heroRight = loadTexture("timur_right.png");

	for (int row = 0; row < LEVEL_H; row++)
	{
		for (int col = 0; col < LEVEL_W; col++)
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
					addSprite(world.get(), grass[rand() % 9], x + 5, y + 5);
				else
					addSprite(world.get(), ground[rand() % 9], x + 5, y + 5);
			}
			else if (c == '^')
				addSprite(world.get(), spikes, x + 5, y + 5);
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
					thing.sprite = addSprite(world.get(), pixel, thing.x, thing.y);
					pixelsTotal++;
				}
				else if (c == 'x')
				{
					thing.y = y + 4;
					thing.sprite = addSprite(world.get(), bugTextures[0], thing.x, thing.y);
				}
				else if (c == 'C')
				{
					thing.y = y + 10;
					thing.sprite = addSprite(world.get(), checkpointOff, thing.x, thing.y);
				}
				else if (c == 'A')
				{
					thing.y = y + 3.5f;
					thing.sprite = addSprite(world.get(), alina, x + 5.5f, thing.y);
					addSprite(world.get(), alinaLabel, x + 5.5f, y + 15);
				}
				else if (c == 'F')
				{
					thing.y = y + 13;
					thing.sprite = addSprite(world.get(), flag, thing.x, thing.y);
					addSprite(world.get(), flagLabel, x + 5.5f, y + 33);
				}
				things.push_back(thing);
			}
		}
	}

	hero = addSprite(world.get(), heroRight, startX, startY);
	hero->setLayer(2); // Тимур рисуется поверх всего на уровне
}

void MyEventHandler::showIntroPage()
{
	std::string page = introPages[introPage];
	page += "\n\n\n\n[Enter] дальше";
	introText->setString(page.c_str());
}

void MyEventHandler::startGame()
{
	inIntro = false;
	introText->setEnabled(false);
	background->setEnabled(true);
	world->setEnabled(true);
	watermark->setEnabled(true);
	hudText->setEnabled(true);

	heroX = startX;
	heroY = startY;
	showMessage("Стрелки или A/D - идти, пробел - прыжок", 4);
	music->play();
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

	speedX = 0;
	if (keys.isKeyDown(nc::KeySym::LEFT) || keys.isKeyDown(nc::KeySym::A))
	{
		speedX = -WALK_SPEED;
		hero->setTexture(heroLeft);
	}
	if (keys.isKeyDown(nc::KeySym::RIGHT) || keys.isKeyDown(nc::KeySym::D))
	{
		speedX = WALK_SPEED;
		hero->setTexture(heroRight);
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

	// Двигаем по Y с гравитацией
	speedY -= GRAVITY * dt;
	if (speedY < -300)
		speedY = -300;
	heroY += speedY * dt;
	onGround = false;
	if (heroInWall())
	{
		if (speedY < 0) // упали на блок
		{
			heroY = std::floor((heroY - HALF) / TILE) * TILE + TILE + HALF;
			onGround = true;
			usedDoubleJump = false;
		}
		else // ударились головой
			heroY = std::floor((heroY + HALF) / TILE) * TILE - HALF - 0.01f;
		speedY = 0;
	}

	// Шипы или упал в яму
	if (tileAt(heroX, heroY - 2) == '^' || heroY < -20)
		die();

	hero->setPosition(std::round(heroX), std::round(heroY));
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
			t.active = false;
			canDoubleJump = true;
			playSound(friendSound);
			showMessage("Алина: Тимур?! Тебя тоже сюда затянуло?\n"
			            "Тимур: Отстань, я сам выберусь.\n"
			            "Алина: Сам ты на эту стену не залезешь.\n"
			            "Прыгай, а в воздухе прыгни ещё раз!", 8);
		}
		else if (t.type == 'F' && dx < 8 && dy < 15)
		{
			levelDone = true;
			playSound(finishSound);
			std::string text = "Уровень пройден!\nПиксели: " + std::to_string(pixels) + " из " +
			                   std::to_string(pixelsTotal) + "\n\nПродолжение следует...";
			showMessage(text.c_str(), 1000);
		}
	}
}

void MyEventHandler::die()
{
	deaths++;
	playSound(hurtSound);
	heroX = startX;
	heroY = startY;
	speedX = 0;
	speedY = 0;
}

char MyEventHandler::tileAt(float x, float y)
{
	int col = (int)std::floor(x / TILE);
	int row = LEVEL_H - 1 - (int)std::floor(y / TILE);
	if (col < 0 || col >= LEVEL_W)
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
