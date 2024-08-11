#ifndef GAME_H
#define GAME_H

#include <SFML/Graphics.hpp>
#include <Snake.h>
#include <Food.h>

class Game {
  public:
    Game();
    void run();
  
  private:
    void processEvents();
    void update();
    void render();
    void handlePlayerInput(sf::Keyboard::Key key, bool isPressed);

    sf::RenderWindow mWindow;
    Snake mSnake;
    Food mFood;
    bool mIsMovingUp;
    bool mIsMovingDown;
    bool mIsMovingLeft;
    bool mIsMovingRight;
};

#endif // GAME_H
