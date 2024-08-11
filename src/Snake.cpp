#include "Snake.h"

Snake::Snake() : mDirection(1, 0), mMoveDelay(sf::seconds(0.1f)) {
  for (int i = 0; i < 3; ++i) {
    sf::RectangleShape segment(sf::Vector2f(20, 20));
    segment.setFillColor(sf::Color::Green);
    segment.setPosition(400 - i * 20, 300);
    mBody.push_back(segment);
  }
}

void Snake::update() {
  mTimeSinceLastMove += mMoveDelay;
  if (mTimeSinceLastMove >= mMoveDelay) {
    mTimeSinceLastMove = sf::Time::Zero;
    for (int i = mBody.size() - 1; i > 0; --i) {
      mBody[i].setPosition(mBody[i - 1].getPosition());
    }
    mBody[0].move(mDirection * 20.f);
  }
}

void Snake::render(sf::RenderWindow& window) {
  for (const auto& segment : mBody) {
    window.draw(segment);
  }
}

void Snake::grow() {
  sf::RectangleShape newSegment(sf::Vector2f(20, 20));
  newSegment.setFillColor(sf::Color::Green);
  newSegment.setPosition(mBody.back().getPosition());
  mBody.push_back(newSegment);
}

bool Snake::checkCollision() const {
  sf::Vector2f headPos = mBody[0].getPosition();
  if (headPos.x < 0 || headPos.x >= 800 || headPos.y < 0 || headPos.y >= 600) {
    return true;
  }
  for (size_t i = 1; i < mBody.size(); ++i) {
    if (mBody[i].getPosition() == headPos) {
      return true;
    }
  }
  return false;
}

sf::Vector2f Snake::getHeadPosition() const {
  return mBody[0].getPosition();
}

void Snake::setDirection(sf::Vector2f direction) {
  mDirection = direction;
}
