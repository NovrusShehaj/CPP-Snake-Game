#include "Food.h"
#include <cstdlib>

Food::Food() {
  mShape.setRadius(10.f);
  mShape.setFillColor(sf::Color::Red);
  respawn();
}

void Food::render(sf::RenderWindow& window) {
  window.draw(mShape);
}

void Food::respawn() {
  int x = (std::rand() % 40) * 20;
  int y = (std::rand() % 30) * 20;
  mShape.setPosition(x, y);
}

sf::Vector2f Food::getPosition() const {
  return mShape.getPosition();
}
