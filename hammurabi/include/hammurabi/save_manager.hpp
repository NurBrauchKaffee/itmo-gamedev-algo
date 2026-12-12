#pragma once

#include "hammurabi/game.hpp"

#include <string>

namespace hammurabi {

bool saveExists(const std::string& path);
bool saveGame(const std::string& path, const Game& game, std::string& error);
bool loadGame(const std::string& path, Game& game, std::string& error);
bool removeSave(const std::string& path);

} // namespace hammurabi
