#include "../utility/RandomGenerator.hpp"
#include "threepp/cameras/PerspectiveCamera.hpp"
#include "threepp/core/Object3D.hpp"
#include "threepp/math/MathUtils.hpp"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdint.h>
#include <stop_token>
#include <thread>

class Seagull {
private:
  std::shared_ptr<threepp::Object3D> model;
  std::mutex positionMutex;
  std::function<void()> behaviour;
  double xPos;
  double yPos;
  double zPos;
  const double defaultXPos;
  const double defaultYPos;
  const double defaultZPos;
  float hungerLevel = 100.f;
  double xDirection;
  double yDirection;
  double zDirection;
  double pitch = 0.0;
  RandomGenerator randomizer;
  std::atomic<bool> fishSeen{false};
  std::atomic<float> fishX{0.f};
  std::atomic<float> fishY{0.f};
  std::atomic<bool> isHunting{false};
  std::shared_ptr<threepp::PerspectiveCamera> perspective;
  std::jthread movementThread;

  void run(std::stop_token stop_token) {
    while (!stop_token.stop_requested()) {
      std::unique_lock<std::mutex> lock(positionMutex);
      auto currentBehaviour = behaviour;
      if (!(hungerLevel <= 0.f)) {
        hungerLevel -= 0.035f;
      }
      lock.unlock();
      currentBehaviour();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  }

  /**
   * Makes the seagull fly in a circular pattern around its current position.
   */
  void flyCircularly() {
    const double deltaTheta = 0.01;
    const double cosDelta = cosf(deltaTheta);
    const double sinDelta = sinf(deltaTheta);

    if (xDirection == 0 && zDirection == 0) {
      xDirection = 0.0;
      zDirection = 1.0;
    }
    double newX = xDirection * cosDelta - zDirection * sinDelta;
    double newZ = xDirection * sinDelta + zDirection * cosDelta;

    double length = sqrtf(newX * newX + newZ * newZ);
    xDirection = newX / length;
    zDirection = newZ / length;

    const double stepSize = 0.1;
    xPos += xDirection * stepSize;
    zPos += zDirection * stepSize;

    if (model) {
      double angle = atan2(xDirection, zDirection);
      this->model->rotation.y = angle + 90.0;
    }

    updateCameraOrientation();
  }

  void updateCameraOrientation() {
    if (!perspective)
      return;
    const double horizontal = std::cos(pitch);
    perspective->position.set(xPos, yPos, zPos);
    perspective->lookAt(threepp::Vector3(
        float(xPos + xDirection * horizontal), float(yPos + yDirection),
        float(zPos + zDirection * horizontal)));
  }

public:
  explicit Seagull(double xPos = 0, double yPos = 0, double zPos = 0,
                   double xDir = 0, double yDir = 0, double zDir = 0)
      : xPos(xPos), yPos(yPos), zPos(zPos), defaultXPos(xPos),
        defaultYPos(yPos), defaultZPos(zPos), xDirection(xDir),
        yDirection(yDir), zDirection(zDir) {
    this->behaviour = []() {
      /* does nothing. Use setBehaviour to set the seagulls behaviour.*/
    };
    float len = sqrtf(xDirection * xDirection + yDirection * yDirection +
                      zDirection * zDirection);
    if (len > 0) {
      xDirection /= len;
      yDirection /= len;
      zDirection /= len;
    }
    this->movementThread =
        std::jthread([this](std::stop_token token) { run(token); });
  };

  enum class Behaviour { FlyCircularly, DiveForFishIfHungry, ReturnToDefault };

  double getXPos() {
    std::lock_guard<std::mutex> lock(positionMutex);
    return this->xPos;
  }
  double getYPos() {
    std::lock_guard<std::mutex> lock(positionMutex);
    return this->yPos;
  }
  double getZPos() {
    std::lock_guard<std::mutex> lock(positionMutex);
    return this->zPos;
  }

  void setBehaviour(Behaviour b, bool overrideHunger = false) {
    std::function<void()> newBehaviour;
    switch (b) {
    case Behaviour::FlyCircularly:
      newBehaviour = [this] { flyCircularly(); };
      break;
    case Behaviour::DiveForFishIfHungry:
      newBehaviour = [this, overrideHunger] {
        diveForFishIfHungry(overrideHunger);
      };
      break;
    case Behaviour::ReturnToDefault:
      newBehaviour = [this] { returnToDefault(); };
      break;
    }

    std::lock_guard<std::mutex> lock(positionMutex);
    behaviour = std::move(newBehaviour);
  }

  uint8_t getHungerLevel() { return this->hungerLevel; }

  // TODO: This random move will probably look very weird, in regards to how a
  // seagul actually moves.
  /**
   * Makes the seagull move in a random direction in only the x and y axis.
   */
  void randomMoveWhileFlying() {
    double xDirection = randomizer.getRandomDouble(0, 100);
    double yDirection = randomizer.getRandomDouble(0, 100);

    const int xPosOrNegDirection = rand() % 2;
    const int yPosOrNegDirection = rand() % 2;

    this->xPos += (xDirection / 100) * xPosOrNegDirection;
    this->yPos += (yDirection / 100) * yPosOrNegDirection;
  }

  void diveForFishIfHungry(bool overrideHunger = false) {
    bool shouldDive = false;
    if (overrideHunger) {
      shouldDive = true;
      std::lock_guard<std::mutex> lock(positionMutex);
      hungerLevel = 49.f;
    }
    if (hungerLevel <= 50.f) {
      shouldDive = true;
    }
    if (shouldDive) {
      if (!fishSeen) {
        pitch *= 0.9;
        yDirection = std::sin(pitch);
        flyCircularly();
        return;
      }
      isHunting = true;
      constexpr double stepSize = 0.1;
      constexpr double minHeight = -10;
      const double dTheta = 0.04 * fishX.load();
      const double c = std::cos(dTheta), s = std::sin(dTheta);
      const double nx = xDirection * c - zDirection * s;
      const double nz = xDirection * s + zDirection * c;
      const double len = std::hypot(nx, nz);
      xDirection = nx / len;
      zDirection = nz / len;

      // pitch: nose down if the blob is below centre, up if above
      pitch -= 0.03 * fishY.load();
      pitch = std::clamp(pitch, -1.2, 0.6);
      yDirection = std::sin(pitch);

      const double horizontal = std::cos(pitch);
      xPos += xDirection * horizontal * stepSize;
      zPos += zDirection * horizontal * stepSize;
      yPos = std::max(minHeight, yPos + yDirection * stepSize);

      if (model)
        model->rotation.y =
            std::atan2(xDirection, zDirection) + threepp::math::PI / 2;
      updateCameraOrientation();
    }
  }

  /**
   * Sets where the fish is seen on a 2d coordinate system from -1 to 1 in x and
   * y directions, so the seagull can know where to aim.
   */
  void setFishTarget(bool seen, float x, float y) {
    fishSeen = seen;
    fishX = x;
    fishY = y;
  }

  /**
   * Flies back to the default position, then resumes circling there.
   *
   * Each tick the heading and pitch are blended a little toward the target,
   * so the turn is smooth instead of snapping.
   */
  void returnToDefault() {
    isHunting = false;

    constexpr double stepSize = 0.1; // distance moved per tick
    constexpr double turnRate =
        0.05; // 0..1, how fast the heading follows the target
    constexpr double arrivalRadius = 1.0; // close enough to count as "back"

    const double dx = defaultXPos - xPos;
    const double dy = defaultYPos - yPos;
    const double dz = defaultZPos - zPos;
    const double horizontalDistance = std::hypot(dx, dz);
    const double distance = std::hypot(horizontalDistance, dy);

    // Arrived: level out and go back to circling.
    if (distance < arrivalRadius) {
      pitch = 0.0;
      yDirection = 0.0;
      flyCircularly();
      return;
    }

    // Yaw: blend the horizontal heading toward the target's direction.
    if (horizontalDistance > 1e-6) {
      const double targetX = dx / horizontalDistance;
      const double targetZ = dz / horizontalDistance;
      double nx = xDirection + (targetX - xDirection) * turnRate;
      double nz = zDirection + (targetZ - zDirection) * turnRate;
      double length = std::hypot(nx, nz);
      if (length < 1e-6) { // heading was exactly opposite: pick the target
        nx = targetX;
        nz = targetZ;
        length = 1.0;
      }
      xDirection = nx / length;
      zDirection = nz / length;
    }

    // Pitch: blend toward the angle that points at the target (negative =
    // down).
    const double targetPitch = std::atan2(dy, horizontalDistance);
    pitch += (targetPitch - pitch) * turnRate;
    yDirection = std::sin(pitch);

    // Move one step along the current heading.
    const double horizontal = std::cos(pitch);
    xPos += xDirection * horizontal * stepSize;
    zPos += zDirection * horizontal * stepSize;
    yPos += yDirection * stepSize;

    if (model) {
      model->rotation.y =
          std::atan2(xDirection, zDirection) + threepp::math::PI / 2;
    }
    updateCameraOrientation();
  }

  bool isSeagullHunting() {
    std::lock_guard<std::mutex> lock(positionMutex);
    return isHunting;
  }

  threepp::Vector3 getViewDirection() {
    std::lock_guard<std::mutex> lock(positionMutex);
    const double horizontal = std::cos(pitch);
    return {float(xDirection * horizontal), float(yDirection),
            float(zDirection * horizontal)};
  }

  void setHungerLevel(float satiationValue) {
    std::lock_guard<std::mutex> lock(positionMutex);
    if (hungerLevel += satiationValue >= 100) {
      hungerLevel = 100.f;
    } else {
      hungerLevel += satiationValue;
    }
  }

  void setXPos(double x) { this->xPos = x; }
  void setModel(std::shared_ptr<threepp::Object3D> obj) { this->model = obj; }
  std::shared_ptr<threepp::Object3D> getModel() { return this->model; }
  void addCameraSensor(std::shared_ptr<threepp::PerspectiveCamera> camera) {
    this->perspective = camera;
  }
};
