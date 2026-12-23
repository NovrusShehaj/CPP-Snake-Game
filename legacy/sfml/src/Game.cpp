#include "Game.h"

Game::Game()
  : mWindow(sf::VideoMode(800, 600), "Snake Game"),
    mIsMovingUp(false), mIsMovingDown(false), mIsMovingLeft(false), mIsMovingRight(false) {
  mWindow.setFramerateLimit(10);
}

void Game::run() {
  while (mWindow.isOpen()) {
    processEvents();
    update();
    render();
  }
}

void Game::processEvents() {
  sf::Event event;
  while (mWindow.pollEvent(event)) {
    if (event.type == sf::Event::Closed)
      mWindow.close();
    if (event.type == sf::Event::KeyPressed)
      handlePlayerInput(event.key.code, true);
    if (event.type == sf::Event::KeyReleased)
      handlePlayerInput(event.key.code, false);
  }
}

void Game::update() {
  mSnake.update();
  if (mSnake.getHeadPosition() == mFood.getPosition()) {
    mSnake.grow();
    mFood.respawn();
  }
  if (mSnake.checkCollision()) {
    mWindow.close();
  }
}

void Game::render() {
  mWindow.clear();
  mSnake.render(mWindow);
  mFood.render(mWindow);
  mWindow.display();
}

void Game::handlePlayerInput(sf::Keyboard::Key key, bool isPressed) {
  if (key == sf::Keyboard::W || key == sf::Keyboard::Up) 
    mIsMovingUp = isPressed;
  if (key == sf::Keyboard::S || key == sf::Keyboard::Down) 
    mIsMovingDown = isPressed;
  if (key == sf::Keyboard::A || key == sf::Keyboard::Left) 
    mIsMovingLeft = isPressed;
  if (key == sf::Keyboard::D || key == sf::Keyboard::Right) 
    mIsMovingRight = isPressed;

  if (mIsMovingUp) mSnake.setDirection({0, -1});
  if (mIsMovingDown) mSnake.setDirection({0, 1});
  if (mIsMovingLeft) mSnake.setDirection({-1, 0});
  if (mIsMovingRight) mSnake.setDirection({1, 0});
}
