#ifndef FOOD_H
#define FOOD_H

#include <SFML/Graphics.hpp>

class Food {
  public:
    Food();
    void render(sf::RenderWindow& window);
    void respawn();
    sf::Vector2f getPosition() const;

  private:
    sf::CircleShape mShape;
};

#endif // FOOD_H
