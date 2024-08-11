# Snake Game

This is a simple Snake game implemented in C++ using the SFML (Simple and Fast Multimedia Library) for handling graphics and input.

## Table of Contents

- [Introduction](#introduction)
- [Features](#features)
- [Requirements](#requirements)
- [Installation](#installation)
- [Usage](#usage)
- [Project Structure](#project-structure)
- [Contributing](#contributing)
- [License](#license)

## Introduction

The Snake game is a classic arcade game where the player controls a snake that moves around the screen, eating food to grow longer. The game ends when the snake collides with the walls or itself.

## Features

- Simple and intuitive controls
- Snake grows longer as it eats food
- Game ends when the snake hits the walls or itself

## Requirements

- C++11 or later
- SFML library

## Installation

### Install SFML

On macOS, you can install SFML using Homebrew:

```sh
brew install sfml
'''

## Make sure to add the following line to either ~/.zshrc or ~/.bash_profile along the correct path for SFML library:
'''sh
export DYLD_LIBRARY_PATH=/opt/homebrew/opt/sfml/lib
'''

## For zshrc:
'''sh
source ~/.zshrc
'''

## for Bash
'''sh
source ~/.bash_profile
'''

## To make the game - inside main project directory run:
'''sh
make
'''

## To run the game:
'''sh
./bin/CPP-Snake-Game
'''

