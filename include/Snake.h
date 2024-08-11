#ifndef SNAKE_H
#define SNAKE_H

#include <SFML/Graphics.hpp>
#include <deque>

class Snake {
  public:
    Snake();
    void update();
    void render(sf::RenderWindow& window);
    void grow();
    bool checkCollision() const;
    sf::Vector2f getHeadPosition() const;
    void setDirection(sf::Vector2f direction);

  private:
    std::deque<sf::RectangleShape> mBody;
    sf::Vector2f mDirection;
    sf::Time mTimeSinceLastMove;
    sf::Time mMoveDelay;
};

#endif // SNAKE_H
