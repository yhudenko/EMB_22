#pragma once
#include <stdint.h>

namespace dino {
constexpr int16_t GROUND_Y = 56;  // лінія землі
constexpr int16_t DINO_X = 10;
constexpr int16_t DINO_W = 16;
constexpr int16_t DINO_H = 16;
constexpr int16_t CACTUS_W = 9;

constexpr float SCORE_PX_PER_POINT = 6.0f;  // стільки пікселів на одне очко
constexpr uint8_t LEG_FRAME_SHIFT = 3;      // кадр бігу змінюється кожні 8 px
}  // namespace dino

class DinoGame {
  public:
    enum class State : uint8_t { Ready, Running, GameOver };
    static constexpr uint8_t MAX_OBSTACLES = 3;

    struct Obstacle {
        float x;
        uint8_t h;
        bool active;
    };

    void reset();                // повернутись у стан Ready
    void onPress();              // натискання кнопки: стрибок (лише під час бігу)
    void onTap();                // короткий тап: старт / повторний старт
    void update(uint32_t dtMs);  // крок симуляції

    State state() const
    {
        return state_;
    }

    bool canExit() const
    {
        return state_ != State::Running;
    }

    uint32_t score() const
    {
        return (uint32_t)(dist / dino::SCORE_PX_PER_POINT);
    }

    float height() const
    {
        return height_;
    }  // висота над землею, пікселі

    bool onGround() const
    {
        return height_ <= 0.0f;
    }

    float distance() const
    {
        return dist;
    }

    uint8_t legFrame() const
    {
        return ((uint32_t)dist >> dino::LEG_FRAME_SHIFT) & 1;
    }  // кадр бігу

    const Obstacle* obstacles() const
    {
        return obs;
    }

  private:
    void spawn();
    bool collides() const;

    State state_ = State::Ready;
    Obstacle obs[MAX_OBSTACLES] = {};
    float height_ = 0.0f;
    float vy = 0.0f;
    float speed = 0.0f;
    float dist = 0.0f;
    float sinceSpawn = 0.0f;
    float gap = 0.0f;
    uint32_t sinceOver = 0;
};
