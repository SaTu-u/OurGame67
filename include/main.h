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

// Всё, что есть на уровне кроме блоков: пиксели, жуки, чекпоинты, Алина, финиш
struct Thing
{
	char type = ' ';      // буква из карты уровня: '*' 'x' 'C' 'A' 'F'
	float x = 0;          // центр по горизонтали
	float y = 0;          // центр по вертикали
	float dir = 1;        // куда идёт жук: 1 вправо, -1 влево
	bool active = true;   // false = пиксель собран или жук раздавлен
	nc::Sprite *sprite = nullptr;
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
	nc::AudioBufferPlayer *loadSound(const char *fileName);
	void playSound(nc::AudioBufferPlayer *sound);
	nc::Sprite *addSprite(nc::SceneNode *parent, nc::Texture *texture, float x, float y);
	void buildLevel();
	void showIntroPage();
	void startGame();
	void showMessage(const char *text, float seconds);
	void updateHero(float dt);
	void updateThings(float dt);
	void die();
	bool isWall(float x, float y);
	bool heroInWall();
	char tileAt(float x, float y);

	// Порядок важен: что объявлено раньше, удаляется позже.
	// Картинки должны жить дольше спрайтов, а шрифт — дольше текста.
	std::vector<std::unique_ptr<nc::Texture>> textures;
	std::unique_ptr<nc::Font> font;
	std::unique_ptr<nc::SceneNode> world; // весь уровень, двигаем его — это и есть камера
	std::vector<std::unique_ptr<nc::Sprite>> sprites;
	std::unique_ptr<nc::TextNode> introText;
	std::unique_ptr<nc::TextNode> hudText;
	std::unique_ptr<nc::TextNode> messageText;

	// Звуки. Звук (буфер) должен жить дольше плеера, который его играет
	std::vector<std::unique_ptr<nc::AudioBuffer>> soundBuffers;
	std::vector<std::unique_ptr<nc::AudioBufferPlayer>> soundPlayers;
	std::unique_ptr<nc::AudioStreamPlayer> music; // фоновая музыка
	nc::AudioBufferPlayer *jumpSound = nullptr;
	nc::AudioBufferPlayer *pixelSound = nullptr;
	nc::AudioBufferPlayer *hurtSound = nullptr;
	nc::AudioBufferPlayer *stompSound = nullptr;
	nc::AudioBufferPlayer *checkpointSound = nullptr;
	nc::AudioBufferPlayer *friendSound = nullptr;
	nc::AudioBufferPlayer *finishSound = nullptr;

	nc::Sprite *background = nullptr;
	nc::Sprite *watermark = nullptr;
	nc::Sprite *hero = nullptr;
	nc::Texture *heroLeft = nullptr;
	nc::Texture *heroRight = nullptr;
	nc::Texture *bugTextures[4] = {}; // вправо 1, вправо 2, влево 1, влево 2
	nc::Texture *checkpointOn = nullptr;

	std::vector<Thing> things;

	bool inIntro = true;
	int introPage = 0;

	float heroX = 0, heroY = 0;
	float speedX = 0, speedY = 0;
	bool onGround = false;
	bool canDoubleJump = false; // Алина научит
	bool usedDoubleJump = false;
	float startX = 0, startY = 0; // где появиться после смерти

	int pixels = 0;
	int pixelsTotal = 0;
	int deaths = 0;
	bool levelDone = false;
	bool metAlina = false;
	float messageTimer = 0;
	float time = 0;
};

#endif
