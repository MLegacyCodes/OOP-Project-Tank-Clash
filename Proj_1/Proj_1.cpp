#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_acodec.h>
#include <cmath>
#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <algorithm>
#include <array>

// ------------------------- Constants -------------------------
const int SCREEN_WIDTH = 1280;
const int SCREEN_HEIGHT = 720;
const float SPEED = 4.0f;
const float ROTATION_SPEED = 0.04f;
const int MAX_BULLETS = 5;
const float BULLET_LIFETIME = 3.5f * 60.0f;
const float BULLET_RADIUS = 5.0f;
const float BULLET_SPEED = 5.0f;
const int MAX_HEALTH = 3;
const float EXPLOSION_VOLUME = 1.0f;
const float BULLET_SOUND_VOLUME = 2.0f;
const int TOTAL_LEVELS = 3;
const int SCORE_PER_KILL = 100;

// ------------------------- Level Struct -------------------------
struct Level {
    const char* background;
    std::vector<std::pair<float, float>> horizontalWalls;
    std::vector<std::pair<float, float>> verticalWalls;
};

// ------------------------- Forward Declarations -------------------------
class GameObject;
class Wall;
class Tank;
class Bullet;
class Game;

// ------------------------- GameObject Base Class -------------------------
class GameObject {
public:
    virtual ~GameObject() = default;
    virtual void update(const bool* keys, const std::vector<std::unique_ptr<Wall>>& walls,
        bool isPlayer, const Tank& otherTank) = 0;
    virtual void draw() const = 0;

    float getX() const { return x; }
    float getY() const { return y; }
    int getWidth() const { return width; }
    int getHeight() const { return height; }

protected:
    GameObject(float x, float y, int width, int height)
        : x(x), y(y), width(width), height(height) {
    }

    float x, y;
    int width, height;
};

// ------------------------- Wall Class -------------------------
class Wall : public GameObject {
public:
    enum class Type { HORIZONTAL, VERTICAL };

    Wall(float x, float y, Type type)
        : GameObject(x, y,
            (type == Type::HORIZONTAL) ? 256 : 8,
            (type == Type::HORIZONTAL) ? 8 : 240),
        type(type) {
    }

    Type getType() const { return type; }

    void update(const bool* keys, const std::vector<std::unique_ptr<Wall>>& walls,
        bool isPlayer, const Tank& otherTank) override {
    }

    void draw() const override {
        al_draw_filled_rectangle(
            x - width / 2.0f, y - height / 2.0f,
            x + width / 2.0f, y + height / 2.0f,
            al_map_rgb(0, 0, 0)
        );
    }

private:
    Type type;
};

// ------------------------- Bullet Class -------------------------
class Bullet : public GameObject {
public:
    Bullet(float x, float y, float angle, int playerId)
        : GameObject(x, y, BULLET_RADIUS * 2, BULLET_RADIUS * 2),
        playerId(playerId) {
        dx = BULLET_SPEED * cos(angle);
        dy = BULLET_SPEED * sin(angle);
        color = (playerId == 1) ? al_map_rgb(255, 0, 0) : al_map_rgb(0, 0, 255);
    }

    void update(const bool* keys, const std::vector<std::unique_ptr<Wall>>& walls,
        bool isPlayer, const Tank& otherTank) override {
        if (!active) return;

        lifetime += 1.0f;
        if (lifetime >= BULLET_LIFETIME) {
            active = false;
            return;
        }

        x += dx;
        y += dy;

        if (x < 0 || x > SCREEN_WIDTH) {
            dx = -dx;
            x = std::max(0.0f, std::min(x, static_cast<float>(SCREEN_WIDTH)));
        }
        if (y < 0 || y > SCREEN_HEIGHT) {
            dy = -dy;
            y = std::max(0.0f, std::min(y, static_cast<float>(SCREEN_HEIGHT)));
        }
    }

    void draw() const override {
        if (!active) return;
        al_draw_filled_circle(x, y, BULLET_RADIUS, color);
    }

    bool isActive() const { return active; }
    int getPlayerId() const { return playerId; }
    void deactivate() { active = false; }

    bool checkCollision(const Wall& wall) {
        float bulletLeft = x - BULLET_RADIUS;
        float bulletRight = x + BULLET_RADIUS;
        float bulletTop = y - BULLET_RADIUS;
        float bulletBottom = y + BULLET_RADIUS;

        float wallLeft = wall.getX() - wall.getWidth() / 2.0f;
        float wallRight = wall.getX() + wall.getWidth() / 2.0f;
        float wallTop = wall.getY() - wall.getHeight() / 2.0f;
        float wallBottom = wall.getY() + wall.getHeight() / 2.0f;

        if (bulletRight < wallLeft || bulletLeft > wallRight ||
            bulletBottom < wallTop || bulletTop > wallBottom) {
            return false;
        }

        if (wall.getType() == Wall::Type::HORIZONTAL) {
            dy = -dy;
        }
        else {
            dx = -dx;
        }

        return true;
    }

    bool checkCollision(const Tank& tank);

private:
    float dx, dy;
    bool active = true;
    float lifetime = 0.0f;
    int playerId;
    ALLEGRO_COLOR color;
};

// ------------------------- Tank Class -------------------------
class Tank : public GameObject {
public:
    Tank(float x, float y, const char* imagePath, int playerId)
        : GameObject(x, y, 0, 0), playerId(playerId) {
        bitmap = al_load_bitmap(imagePath);
        if (bitmap) {
            width = al_get_bitmap_width(bitmap);
            height = al_get_bitmap_height(bitmap);
        }
        else {
            std::cerr << "Failed to load tank image: " << imagePath << std::endl;
        }
    }

    ~Tank() {
        if (bitmap) al_destroy_bitmap(bitmap);
    }

    void update(const bool* keys, const std::vector<std::unique_ptr<Wall>>& walls,
        bool isPlayer, const Tank& otherTank) override {
        if (!isAlive()) return;

        float nextX = x;
        float nextY = y;
        float nextAngle = angle;

        if (isPlayer) {
            if (keys[ALLEGRO_KEY_S]) {
                nextX -= SPEED * cos(angle);
                nextY -= SPEED * sin(angle);
            }
            if (keys[ALLEGRO_KEY_W]) {
                nextX += SPEED * cos(angle);
                nextY += SPEED * sin(angle);
            }
            if (keys[ALLEGRO_KEY_A]) {
                nextAngle -= ROTATION_SPEED;
            }
            if (keys[ALLEGRO_KEY_D]) {
                nextAngle += ROTATION_SPEED;
            }
        }
        else {
            if (keys[ALLEGRO_KEY_DOWN]) {
                nextX -= SPEED * cos(angle);
                nextY -= SPEED * sin(angle);
            }
            if (keys[ALLEGRO_KEY_UP]) {
                nextX += SPEED * cos(angle);
                nextY += SPEED * sin(angle);
            }
            if (keys[ALLEGRO_KEY_LEFT]) {
                nextAngle -= ROTATION_SPEED;
            }
            if (keys[ALLEGRO_KEY_RIGHT]) {
                nextAngle += ROTATION_SPEED;
            }
        }

        if (!checkWallCollision(nextX, nextY, walls) && !checkTankCollision(nextX, nextY, otherTank)) {
            x = nextX;
            y = nextY;
            angle = nextAngle;
        }

        x = std::max(width / 2.0f, std::min(x, SCREEN_WIDTH - width / 2.0f));
        y = std::max(height / 2.0f, std::min(y, SCREEN_HEIGHT - height / 2.0f));
    }

    void draw() const override {
        if (!isAlive()) return;

        float halfW = width / 2.0f;
        float halfH = height / 2.0f;

        ALLEGRO_TRANSFORM transform;
        al_identity_transform(&transform);
        al_translate_transform(&transform, -halfW, -halfH);
        al_rotate_transform(&transform, angle);
        al_translate_transform(&transform, x, y);
        al_use_transform(&transform);

        al_draw_bitmap(bitmap, 0, 0, 0);
        al_identity_transform(&transform);
        al_use_transform(&transform);

        float healthBarWidth = width;
        float healthBarHeight = 5.0f;
        float healthPercentage = static_cast<float>(health) / MAX_HEALTH;

        al_draw_filled_rectangle(
            x - healthBarWidth / 2, y - height / 2 - 10,
            x + healthBarWidth / 2, y - height / 2 - 5,
            al_map_rgb(100, 100, 100)
        );

        al_draw_filled_rectangle(
            x - healthBarWidth / 2, y - height / 2 - 10,
            x - healthBarWidth / 2 + healthBarWidth * healthPercentage, y - height / 2 - 5,
            al_map_rgb(0, 255, 0)
        );
    }

    float getAngle() const { return angle; }
    int getPlayerId() const { return playerId; }
    int getHealth() const { return health; }
    bool isAlive() const { return health > 0; }
    void takeDamage() { if (health > 0) health--; }

    std::pair<float, float> getBulletSpawnPoint() const {
        float barrelLength = width / 2.0f;
        float bx = x + barrelLength * cos(angle);
        float by = y + barrelLength * sin(angle);
        return { bx, by };
    }

private:
    bool checkWallCollision(float nextX, float nextY, const std::vector<std::unique_ptr<Wall>>& walls) const {
        float tankLeft = nextX - width / 2.0f;
        float tankRight = nextX + width / 2.0f;
        float tankTop = nextY - height / 2.0f;
        float tankBottom = nextY + height / 2.0f;

        for (const auto& wall : walls) {
            float wallLeft = wall->getX() - wall->getWidth() / 2.0f;
            float wallRight = wall->getX() + wall->getWidth() / 2.0f;
            float wallTop = wall->getY() - wall->getHeight() / 2.0f;
            float wallBottom = wall->getY() + wall->getHeight() / 2.0f;

            if (!(tankRight < wallLeft || tankLeft > wallRight ||
                tankBottom < wallTop || tankTop > wallBottom)) {
                return true;
            }
        }
        return false;
    }

    bool checkTankCollision(float nextX, float nextY, const Tank& otherTank) const {
        if (!otherTank.isAlive()) return false;

        float tank1Left = nextX - width / 2.0f;
        float tank1Right = nextX + width / 2.0f;
        float tank1Top = nextY - height / 2.0f;
        float tank1Bottom = nextY + height / 2.0f;

        float tank2Left = otherTank.getX() - otherTank.getWidth() / 2.0f;
        float tank2Right = otherTank.getX() + otherTank.getWidth() / 2.0f;
        float tank2Top = otherTank.getY() - otherTank.getHeight() / 2.0f;
        float tank2Bottom = otherTank.getY() + otherTank.getHeight() / 2.0f;

        return !(tank1Right < tank2Left || tank1Left > tank2Right ||
            tank1Bottom < tank2Top || tank1Top > tank2Bottom);
    }

    float angle = 0.0f;
    int playerId;
    int health = MAX_HEALTH;
    ALLEGRO_BITMAP* bitmap = nullptr;
};

// Bullet-Tank collision check implementation
bool Bullet::checkCollision(const Tank& tank) {
    if (!tank.isAlive()) return false;

    float tankLeft = tank.getX() - tank.getWidth() / 2.0f;
    float tankRight = tank.getX() + tank.getWidth() / 2.0f;
    float tankTop = tank.getY() - tank.getHeight() / 2.0f;
    float tankBottom = tank.getY() + tank.getHeight() / 2.0f;

    float closestX = std::max(tankLeft, std::min(x, tankRight));
    float closestY = std::max(tankTop, std::min(y, tankBottom));

    float distanceX = x - closestX;
    float distanceY = y - closestY;
    float distanceSquared = (distanceX * distanceX) + (distanceY * distanceY);

    return distanceSquared < (BULLET_RADIUS * BULLET_RADIUS);
}

// ------------------------- Game Class -------------------------
class Game {
public:
    static Game& getInstance() {
        static Game instance;
        return instance;
    }

    Game(const Game&) = delete;
    void operator=(const Game&) = delete;

    bool init() {
        if (!al_init()) {
            std::cerr << "Failed to initialize Allegro!" << std::endl;
            return false;
        }

        if (!al_install_keyboard()) {
            std::cerr << "Failed to initialize keyboard!" << std::endl;
            return false;
        }

        if (!al_init_image_addon()) {
            std::cerr << "Failed to initialize image addon!" << std::endl;
            return false;
        }

        if (!al_init_primitives_addon()) {
            std::cerr << "Failed to initialize primitives addon!" << std::endl;
            return false;
        }

        if (!al_init_font_addon()) {
            std::cerr << "Failed to initialize font addon!" << std::endl;
            return false;
        }

        if (!al_init_ttf_addon()) {
            std::cerr << "Failed to initialize TTF addon!" << std::endl;
            return false;
        }

        if (!al_install_audio()) {
            std::cerr << "Failed to initialize audio!" << std::endl;
            return false;
        }

        if (!al_init_acodec_addon()) {
            std::cerr << "Failed to initialize audio codecs!" << std::endl;
            return false;
        }

        if (!al_reserve_samples(2)) {
            std::cerr << "Failed to reserve samples!" << std::endl;
            return false;
        }

        explosion_sound = al_load_sample("explosion.wav");
        if (!explosion_sound) {
            std::cerr << "Failed to load explosion sound!" << std::endl;
        }

        bullet_sound = al_load_sample("bullet.wav");
        if (!bullet_sound) {
            std::cerr << "Failed to load bullet sound!" << std::endl;
        }

        display = al_create_display(SCREEN_WIDTH, SCREEN_HEIGHT);
        if (!display) {
            std::cerr << "Failed to create display!" << std::endl;
            return false;
        }

        timer = al_create_timer(1.0 / 60.0);
        if (!timer) {
            std::cerr << "Failed to create timer!" << std::endl;
            return false;
        }

        queue = al_create_event_queue();
        if (!queue) {
            std::cerr << "Failed to create event queue!" << std::endl;
            return false;
        }

        font = al_load_ttf_font("arial.ttf", 36, 0);
        if (!font) {
            std::cerr << "Failed to load font! Using default." << std::endl;
        }

        small_font = al_load_ttf_font("arial.ttf", 24, 0);
        if (!small_font) {
            std::cerr << "Failed to load small font! Using default." << std::endl;
        }

        // Initialize level data
        levels[0] = {
            "lvl1.jpg",
            {{128, 360}, {892, 240}, {768, 480}, {384, 600}, {1152, 480}},
            {{256, 244}, {512, 240}, {768, 120}, {512, 600}, {768, 600}}
        };

        levels[1] = {
            "lvl2.jpg",
            {{130, 360}, {384, 360}, {1150, 360}, {894, 360}},
            {{256, 240}, {512, 476}, {768, 478}, {512, 120}, {768, 120}, {1024, 240}}
        };

        levels[2] = {
            "lvl3.jpg",
            {{768, 120}, {1024, 360}, {768, 360}, {256, 360}, {512, 240}},
            {{384, 240}, {384, 480}, {640, 480}, {896, 240}}
        };

        // Load first level (now using 0-index)
        loadLevel(0);

        al_register_event_source(queue, al_get_keyboard_event_source());
        al_register_event_source(queue, al_get_timer_event_source(timer));
        al_register_event_source(queue, al_get_display_event_source(display));

        al_start_timer(timer);
        return true;
    }

    void run() {
        while (running) {
            ALLEGRO_EVENT ev;
            al_wait_for_event(queue, &ev);

            if (ev.type == ALLEGRO_EVENT_TIMER) {
                update();
                redraw = true;
            }
            else if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
                running = false;
            }
            else if (ev.type == ALLEGRO_EVENT_KEY_DOWN) {
                if (ev.keyboard.keycode < ALLEGRO_KEY_MAX) {
                    keys[ev.keyboard.keycode] = true;
                }

                if (ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE)
                    running = false;

                if (game_over && ev.keyboard.keycode == ALLEGRO_KEY_R) {
                    reset();
                }

                if (!game_over && ev.keyboard.keycode == ALLEGRO_KEY_Q) {
                    if (countPlayerBullets(1) < MAX_BULLETS && tank1->isAlive()) {
                        auto spawn = tank1->getBulletSpawnPoint();
                        bullets.emplace_back(spawn.first, spawn.second, tank1->getAngle(), 1);
                        playBulletSound();
                    }
                }

                if (!game_over && ev.keyboard.keycode == ALLEGRO_KEY_SPACE) {
                    if (countPlayerBullets(2) < MAX_BULLETS && tank2->isAlive()) {
                        auto spawn = tank2->getBulletSpawnPoint();
                        bullets.emplace_back(spawn.first, spawn.second, tank2->getAngle(), 2);
                        playBulletSound();
                    }
                }
            }
            else if (ev.type == ALLEGRO_EVENT_KEY_UP) {
                if (ev.keyboard.keycode < ALLEGRO_KEY_MAX) {
                    keys[ev.keyboard.keycode] = false;
                }
            }

            if (redraw && al_is_event_queue_empty(queue)) {
                redraw = false;
                render();
            }
        }
    }

    void playExplosionSound() {
        if (explosion_sound) {
            al_play_sample(explosion_sound, EXPLOSION_VOLUME, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
        }
    }

    void playBulletSound() {
        if (bullet_sound) {
            al_play_sample(bullet_sound, BULLET_SOUND_VOLUME, 0.0, 1.0, ALLEGRO_PLAYMODE_ONCE, NULL);
        }
    }

private:
    Game() : display(nullptr), timer(nullptr), queue(nullptr), font(nullptr), small_font(nullptr),
        background(nullptr), explosion_sound(nullptr), bullet_sound(nullptr),
        running(true), redraw(true), game_over(false), winner(0), currentLevel(0),
        player1Score(0), player2Score(0) {
        std::fill(std::begin(keys), std::end(keys), false);
    }

    ~Game() {
        cleanup();
    }

    void cleanup() {
        if (background) al_destroy_bitmap(background);
        if (font) al_destroy_font(font);
        if (small_font) al_destroy_font(small_font);
        if (explosion_sound) al_destroy_sample(explosion_sound);
        if (bullet_sound) al_destroy_sample(bullet_sound);
        if (timer) al_destroy_timer(timer);
        if (queue) al_destroy_event_queue(queue);
        if (display) al_destroy_display(display);
    }

    void loadLevel(int level) {
        // Clear existing walls
        walls.clear();

        // Load background
        if (background) al_destroy_bitmap(background);
        background = al_load_bitmap(levels[level].background);
        if (!background) {
            std::cerr << "Failed to load background for level " << level + 1 << std::endl;
        }

        // Create walls for the level
        for (const auto& pos : levels[level].horizontalWalls) {
            walls.push_back(std::make_unique<Wall>(pos.first, pos.second, Wall::Type::HORIZONTAL));
        }
        for (const auto& pos : levels[level].verticalWalls) {
            walls.push_back(std::make_unique<Wall>(pos.first, pos.second, Wall::Type::VERTICAL));
        }

        // Reset tank positions based on level
        if (level == 0) {
            tank1 = std::make_unique<Tank>(200, 570, "tank1.png", 1);
            tank2 = std::make_unique<Tank>(1000, 150, "tank2.png", 2);
        }
        else if (level == 1) {
            tank1 = std::make_unique<Tank>(200, 150, "tank1.png", 1);
            tank2 = std::make_unique<Tank>(1000, 570, "tank2.png", 2);
        }
        else if (level == 2) {
            // Custom positions for level 3
            tank1 = std::make_unique<Tank>(100, 160, "tank1.png", 1);
            tank2 = std::make_unique<Tank>(1000, 660, "tank2.png", 2);
        }

        // Clear bullets when loading new level
        bullets.clear();
    }

    void reset() {
        currentLevel = 0; // Reset to first level (0-indexed)
        player1Score = 0;
        player2Score = 0;
        loadLevel(currentLevel);
        bullets.clear();
        game_over = false;
        winner = 0;
    }

    int countPlayerBullets(int playerId) const {
        return std::count_if(bullets.begin(), bullets.end(),
            [playerId](const Bullet& b) { return b.isActive() && b.getPlayerId() == playerId; });
    }

    void update() {
        if (game_over) return;

        tank1->update(keys, walls, true, *tank2);
        tank2->update(keys, walls, false, *tank1);

        // Create a list of bullets to remove after iteration
        std::vector<size_t> bulletsToRemove;

        // Update bullets and check collisions
        for (size_t i = 0; i < bullets.size(); i++) {
            if (!bullets[i].isActive()) {
                bulletsToRemove.push_back(i);
                continue;
            }

            bullets[i].update(keys, walls, false, *tank1);

            // Check collisions with walls
            for (const auto& wall : walls) {
                bullets[i].checkCollision(*wall);
            }

            // Check bullet collisions with tanks
            bool bulletHit = false;
            if (bullets[i].getPlayerId() != 1 && bullets[i].checkCollision(*tank1) && tank1->isAlive()) {
                tank1->takeDamage();
                bulletHit = true;
                playExplosionSound();
                if (!tank1->isAlive()) {
                    player2Score += SCORE_PER_KILL;
                    if (currentLevel < TOTAL_LEVELS - 1) {  // -1 because it's 0-indexed now
                        currentLevel++;
                        loadLevel(currentLevel);
                        return; // Exit early as we've loaded a new level
                    }
                    else {
                        game_over = true;
                        determineWinner();
                    }
                }
            }
            else if (bullets[i].getPlayerId() != 2 && bullets[i].checkCollision(*tank2) && tank2->isAlive()) {
                tank2->takeDamage();
                bulletHit = true;
                playExplosionSound();
                if (!tank2->isAlive()) {
                    player1Score += SCORE_PER_KILL;
                    if (currentLevel < TOTAL_LEVELS - 1) {  // -1 because it's 0-indexed now
                        currentLevel++;
                        loadLevel(currentLevel);
                        return; // Exit early as we've loaded a new level
                    }
                    else {
                        game_over = true;
                        determineWinner();
                    }
                }
            }

            if (bulletHit) {
                bulletsToRemove.push_back(i);
            }
        }

        // Remove bullets in reverse order to maintain correct indices
        std::sort(bulletsToRemove.rbegin(), bulletsToRemove.rend());
        for (size_t index : bulletsToRemove) {
            if (index < bullets.size()) { // Safety check
                bullets.erase(bullets.begin() + index);
            }
        }
    }

    void determineWinner() {
        if (player1Score > player2Score) {
            winner = 1;
        }
        else if (player2Score > player1Score) {
            winner = 2;
        }
        else {
            winner = 0; // Draw
        }
    }

    void render() {
        al_clear_to_color(al_map_rgb(0, 0, 0));

        if (background) {
            al_draw_bitmap(background, 0, 0, 0);
        }

        // Draw all walls
        for (const auto& wall : walls) {
            wall->draw();
        }

        // Draw the tanks
        tank1->draw();
        tank2->draw();

        // Draw all bullets
        for (const auto& bullet : bullets) {
            bullet.draw();
        }

        // Draw level indicator
        if (font) {
            std::string levelText = "Level: " + std::to_string(currentLevel + 1); // +1 for display
            al_draw_text(font, al_map_rgb(255, 255, 255),
                20, 20, ALLEGRO_ALIGN_LEFT,
                levelText.c_str());
        }

        // Draw scores
        if (small_font) {
            std::string score1Text = "Player 1: " + std::to_string(player1Score);
            std::string score2Text = "Player 2: " + std::to_string(player2Score);

            al_draw_text(small_font, al_map_rgb(255, 0, 0),
                SCREEN_WIDTH - 20, 20, ALLEGRO_ALIGN_RIGHT,
                score1Text.c_str());

            al_draw_text(small_font, al_map_rgb(0, 0, 255),
                SCREEN_WIDTH - 20, 50, ALLEGRO_ALIGN_RIGHT,
                score2Text.c_str());
        }

        // Draw game over message if game is over
        if (game_over && font) {
            std::string message;
            if (winner == 0) {
                message = "It's a draw! Final Scores - P1: " + std::to_string(player1Score) +
                    " P2: " + std::to_string(player2Score) + " Press R to restart";
            }
            else {
                message = "Player " + std::to_string(winner) + " wins! Final Scores - P1: " +
                    std::to_string(player1Score) + " P2: " + std::to_string(player2Score) +
                    " Press R to restart";
            }

            al_draw_text(font, al_map_rgb(0, 0, 0),
                SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2,
                ALLEGRO_ALIGN_CENTER,
                message.c_str());
        }

        al_flip_display();
    }

    ALLEGRO_DISPLAY* display;
    ALLEGRO_TIMER* timer;
    ALLEGRO_EVENT_QUEUE* queue;
    ALLEGRO_FONT* font;
    ALLEGRO_FONT* small_font;
    ALLEGRO_BITMAP* background;
    ALLEGRO_SAMPLE* explosion_sound;
    ALLEGRO_SAMPLE* bullet_sound;

    std::unique_ptr<Tank> tank1;
    std::unique_ptr<Tank> tank2;
    std::vector<std::unique_ptr<Wall>> walls;
    std::vector<Bullet> bullets;
    bool keys[ALLEGRO_KEY_MAX];
    bool running;
    bool redraw;
    bool game_over;
    int winner;
    int currentLevel;
    int player1Score;
    int player2Score;
    std::array<Level, TOTAL_LEVELS> levels;
};

// ------------------------- Main -------------------------
int main() {
    if (!Game::getInstance().init()) {
        std::cerr << "Failed to initialize game." << std::endl;
        return -1;
    }

    Game::getInstance().run();
    return 0;
}