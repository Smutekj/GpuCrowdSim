#pragma once

#include <queue>
#include <functional>

#include <View.h>

#include "Utils/Vector2.h"

class GameObject;
class PostOffice;

struct Camera
{
  enum class MoveState
  {
    FollowingPlayer,
    Fixed,
    MovingToPosition,
    FollowingPath,
  };
  enum class SizeState
  {
    FollowingPlayer,
    Fixed,
    Resizing,
  };

  Camera(utils::Vector2f center, utils::Vector2f size, PostOffice &m_messenger);

  void update(float dt);

  void startMovingTo(utils::Vector2f target, float duration, std::function<void(Camera &)> callback = [](Camera &) {});

  void setPostition(const utils::Vector2f &pos);
  utils::Vector2f getPostition() const;
  void setAngle(float angle);
  float getAngle() const;
  void zoom(float factor);
  void setSize(const utils::Vector2f &size);
  void setSpeed(float speed);

  void startFollowingPath(std::deque<utils::Vector2f> path, float duration, std::function<void(Camera &)> callback = [](Camera &) {});
  void followPath(float dt);
  void startChangingSize(utils::Vector2f size, float duration, std::function<void(Camera &)> callback = [](Camera &) {});
  void shake(utils::Vector2f amplitude, float period, float decay, float duration);
  View getView() const;

  void setFolowee(GameObject *followee);

private:
  bool moveToTarget(float dt);
  void resizeToTarget(float dt);
  void followPlayer(float dt);

public:
  MoveState m_move_state = MoveState::FollowingPlayer;
  SizeState m_view_size_state = SizeState::FollowingPlayer;

  bool m_bounded = false;
  Rectf m_world_bounds;
  Rectf m_threshold_rect = Rectf{0.5f, 0.5f, 0.f, 0.f};
  bool m_can_move_x = true;
  bool m_can_move_y = true;

private:
  GameObject *m_followee = nullptr;

  float m_move_view_time = 0.;
  float m_move_view_duration = 5.;
  float m_max_view_speed = 150.;
  float m_size_change_speed = 1.;
  float m_resize_view_duration;
  float m_resize_view_time = 0.f;

  utils::Vector2f m_view_target_size;
  utils::Vector2f m_view_target;
  utils::Vector2f m_view_velocity = {0};

  View m_default_view;
  View m_view;

  bool m_player_near_edge = false;

  PostOffice &m_messanger;

  std::function<void(Camera &)> m_on_reaching_target_callback = [](Camera &) {};

  std::deque<utils::Vector2f> m_path;

  struct ShakeData
  {
    float time;
    float decay;
    float period;
    utils::Vector2f amplitude;
  };

  std::vector<ShakeData> m_shakes;
  bool m_shaking = false;
  float m_shake_time = 0.f;
  float m_shake_duration = 1.f;
  utils::Vector2f m_displacement;
};
