#ifndef CLASS_MYEVENTHANDLER
#define CLASS_MYEVENTHANDLER

#include <ncine/IAppEventHandler.h>
#include <ncine/IInputEventHandler.h>
#include <ncine/SceneNode.h>
#include <ncine/Texture.h>
#include <ncine/Sprite.h>
#include <ncine/Font.h>
#include <ncine/TextNode.h>
#include <ncine/AudioBuffer.h>
#include <ncine/AudioBufferPlayer.h>
#include <ncine/AudioStreamPlayer.h>

#include <memory>
#include <vector>

namespace ncine {

class AppConfiguration;

}

namespace nc = ncine;

// Какой сейчас экран
enum Screen
{
	INTRO,   // текст перед игрой
	GAME,    // уровни
	OUTRO,   // текст после игры
	THE_END  // конец и титры
};

// Всё, что есть на уровне кроме блоков: пиксели, жуки, чекпоинты, друзья, финиш
struct Thing
{
	char type = ' ';      // буква из карты уровня: '*' 'x' 'C' 'A' 'E' 'F'
	float x = 0;          // центр по горизонтали
	float y = 0;          // центр по вертикали
	float dir = 1;        // куда идёт жук: 1 вправо, -1 влево
	bool active = true;   // false = пиксель собран или жук раздавлен
	nc::Sprite *sprite = nullptr;
	nc::Sprite *label = nullptr; // подпись над Алиной, Егором и финишем
};

class MyEventHandler :
    public nc::IAppEventHandler,
    public nc::IInputEventHandler
{
  public:
	void onPreInit(nc::AppConfiguration &config) override;
	void onInit() override;
	void onFrameStart() override;

	void onKeyPressed(const nc::KeyboardEvent &event) override;

  private:
	nc::Texture *loadTexture(const char *fileName);
	nc::Sprite *addSprite(nc::SceneNode *parent, nc::Texture *texture, float x, float y);
	nc::Sprite *addLevelSprite(nc::Texture *texture, float x, float y);
	nc::AudioBufferPlayer *loadSound(const char *fileName);
	void playSound(nc::AudioBufferPlayer *sound);
	void loadTextures();
	void buildLevel();
	void startLevel(int number);
	void showGame(bool visible);
	void showPage();
	void nextPage();
	void showMessage(const char *text, float seconds);
	void updateHero(float dt);
	void updateThings(float dt);
	void updateFriends(float dt);
	void finishLevel();
	void theEnd();
	void die();
	bool isWall(float x, float y);
	bool heroInWall();
	char tileAt(float x, float y);

	// Порядок важен: что объявлено раньше, удаляется позже.
	// Картинки должны жить дольше спрайтов, а шрифт — дольше текста.
	std::vector<std::unique_ptr<nc::Texture>> textures;
	std::unique_ptr<nc::Font> font;
	std::unique_ptr<nc::SceneNode> world; // весь уровень, двигаем его — это и есть камера
	std::vector<std::unique_ptr<nc::Sprite>> sprites;      // спрайты на всю игру
	std::vector<std::unique_ptr<nc::Sprite>> levelSprites; // спрайты уровня, удаляются при смене уровня
	std::unique_ptr<nc::TextNode> pageText;
	std::unique_ptr<nc::TextNode> hudText;
	std::unique_ptr<nc::TextNode> messageText;

	// Звуки. Звук (буфер) должен жить дольше плеера, который его играет
	std::vector<std::unique_ptr<nc::AudioBuffer>> soundBuffers;
	std::vector<std::unique_ptr<nc::AudioBufferPlayer>> soundPlayers;
	std::unique_ptr<nc::AudioStreamPlayer> music; // музыку не грузим целиком, а читаем по кусочку
	nc::AudioBufferPlayer *jumpSound = nullptr;
	nc::AudioBufferPlayer *pixelSound = nullptr;
	nc::AudioBufferPlayer *hurtSound = nullptr;
	nc::AudioBufferPlayer *stompSound = nullptr;
	nc::AudioBufferPlayer *dashSound = nullptr;
	nc::AudioBufferPlayer *checkpointSound = nullptr;
	nc::AudioBufferPlayer *friendSound = nullptr;
	nc::AudioBufferPlayer *finishSound = nullptr;

	// Картинки
	nc::Texture *backgrounds[2] = {};
	nc::Texture *grass[9] = {};
	nc::Texture *ground[9] = {};
	nc::Texture *spikesTexture = nullptr;
	nc::Texture *pixelTexture = nullptr;
	nc::Texture *checkpointOff = nullptr;
	nc::Texture *checkpointOn = nullptr;
	nc::Texture *alinaTexture = nullptr;
	nc::Texture *alinaLabel = nullptr;
	nc::Texture *egorTexture = nullptr;
	nc::Texture *egorLabel = nullptr;
	nc::Texture *flagTexture = nullptr;
	nc::Texture *flagLabel = nullptr;
	nc::Texture *bugTextures[4] = {}; // вправо 1, вправо 2, влево 1, влево 2
	nc::Texture *heroLeft = nullptr;
	nc::Texture *heroRight = nullptr;

	nc::Sprite *background = nullptr;
	nc::Sprite *watermark = nullptr;
	nc::Sprite *hero = nullptr;
	nc::Sprite *dashTrail = nullptr;
	nc::Sprite *alinaFollower = nullptr;
	nc::Sprite *egorFollower = nullptr;

	std::vector<Thing> things;

	Screen screen = INTRO;
	const char **pages = nullptr; // какой текст показываем: вступление или концовку
	int pageCount = 0;
	int page = 0;

	const char **level = nullptr; // карта текущего уровня
	int levelNumber = 1;
	int levelW = 0;               // ширина уровня в клетках

	float heroX = 0, heroY = 0;
	float speedX = 0, speedY = 0;
	bool lookRight = true;
	bool onGround = false;
	float startX = 0, startY = 0; // где появиться после смерти

	bool canDoubleJump = false;   // Алина научит
	bool usedDoubleJump = false;
	bool canDash = false;         // Егор научит
	bool usedDash = false;
	float dashTimer = 0;

	bool alinaWithUs = false;     // Алина идёт за Тимуром
	bool egorWithUs = false;      // Егор идёт за Тимуром
	float alinaX = 0, alinaY = 0;
	float egorX = 0, egorY = 0;

	int pixels = 0;
	int pixelsTotal = 0;
	int deaths = 0;
	bool levelDone = false;
	float messageTimer = 0;
	float time = 0;
};

#endif
