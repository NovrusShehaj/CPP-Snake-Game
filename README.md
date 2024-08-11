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

Here is the updated and organized section of your `README.md` file:

### Installation

#### Install SFML

On macOS, you can install SFML using Homebrew:

```sh
brew install sfml
```

#### Set the `DYLD_LIBRARY_PATH`

Make sure to add the following line to either `~/.zshrc` or `~/.bash_profile` with the correct path for the SFML library:

```sh
export DYLD_LIBRARY_PATH=/opt/homebrew/opt/sfml/lib
```

#### Source the Configuration File

For `zsh` (default on macOS):

```sh
source ~/.zshrc
```

For `bash`:

```sh
source ~/.bash_profile
```

### Building and Running the Game

#### Build the Game

Inside the main project directory, run:

```sh
make
```

#### Run the Game

To run the game, execute:

```sh
./bin/CPP-Snake-Game
```

