#include "hammurabi/game.hpp"
#include "hammurabi/save_manager.hpp"

#include <charconv>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

namespace {

constexpr long long kMaxInputValue = 1'000'000'000;

std::string trim(const std::string& text) {
    const std::string whitespace = " \t\r\n";
    const std::size_t begin = text.find_first_not_of(whitespace);
    if (begin == std::string::npos) {
        return {};
    }
    const std::size_t end = text.find_last_not_of(whitespace);
    return text.substr(begin, end - begin + 1);
}

std::string lowerAscii(std::string text) {
    for (char& character : text) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return text;
}

bool isQuitWord(const std::string& text) {
    const std::string word = lowerAscii(trim(text));
    return word == "q" || word == "quit" || word == "выход";
}

std::uint32_t randomSeed() {
    if (const char* text = std::getenv("HAMMURABI_SEED")) {
        std::uint32_t seed = 0;
        const std::string value = trim(text);
        const char* begin = value.data();
        const char* end = begin + value.size();
        const auto result = std::from_chars(begin, end, seed);
        if (result.ec == std::errc() && result.ptr == end) {
            return seed;
        }
    }
    std::random_device device;
    return device();
}

std::string savePath() {
    if (const char* text = std::getenv("HAMMURABI_SAVE")) {
        const std::string value = trim(text);
        if (!value.empty()) {
            return value;
        }
    }
    return "hammurabi_save.txt";
}

void printResources(const hammurabi::GameState& state) {
    // В докладе показываем целое количество бушелей (округление вниз).
    const long long grain = static_cast<long long>(state.grain);

    std::cout << "\nО повелитель, пощади нас! У нас только "
              << state.population << ' '
              << hammurabi::plural(state.population, "человек", "человека", "человек")
              << ", " << grain << ' '
              << hammurabi::plural(grain, "бушель", "бушеля", "бушелей")
              << " пшеницы и " << state.land << ' '
              << hammurabi::plural(state.land, "акр", "акра", "акров")
              << " земли!\n";
}

void printReport(const hammurabi::GameState& state) {
    std::cout << "\nМой повелитель, соизволь поведать тебе\n\n";
    std::cout << "  в году " << state.year << " твоего высочайшего правления\n\n";

    const hammurabi::RoundReport& report = state.lastRound;
    if (state.hasLastRound) {
        if (report.starvationDeaths > 0) {
            std::cout << "  " << report.starvationDeaths << ' '
                      << hammurabi::plural(report.starvationDeaths,
                                             "человек умер", "человека умерли", "человек умерли")
                      << " с голоду";
            if (report.arrivals > 0) {
                std::cout << ", и " << report.arrivals << ' '
                          << hammurabi::plural(report.arrivals,
                                                 "человек прибыл", "человека прибыли",
                                                 "человек прибыли")
                          << " в наш великий город";
            }
            std::cout << ";\n";
        } else if (report.arrivals > 0) {
            std::cout << "  " << report.arrivals << ' '
                      << hammurabi::plural(report.arrivals,
                                             "человек прибыл", "человека прибыли",
                                             "человек прибыли")
                      << " в наш великий город;\n";
        }

        if (report.plague) {
            std::cout << "  Чума уничтожила половину населения;\n";
        }
    }

    std::cout << "  Население города сейчас составляет " << state.population << ' '
              << hammurabi::plural(state.population, "человек", "человека", "человек")
              << ";\n";

    if (state.hasLastRound) {
        if (report.plantedAcres == 0) {
            std::cout << "  Мы ничего не собрали;\n";
        } else {
            std::cout << "  Мы собрали " << report.harvestTotal << ' '
                      << hammurabi::plural(report.harvestTotal,
                                             "бушель", "бушеля", "бушелей")
                      << " пшеницы, по " << report.yieldPerAcre << ' '
                      << hammurabi::plural(report.yieldPerAcre,
                                             "бушелю", "бушеля", "бушелей")
                      << " с акра;\n";
        }
        const long long ratsLostForDisplay =
            static_cast<long long>(report.ratsLost);
        const long long grainForDisplay = static_cast<long long>(state.grain);
        std::cout << "  Крысы истребили " << ratsLostForDisplay << ' '
                  << hammurabi::plural(ratsLostForDisplay,
                                         "бушель", "бушеля", "бушелей")
                  << " пшеницы; сейчас в амбарах "
                  << grainForDisplay << ' '
                  << hammurabi::plural(grainForDisplay,
                                         "бушель", "бушеля", "бушелей")
                  << ";\n";
    } else {
        const long long grainForDisplay = static_cast<long long>(state.grain);
        std::cout << "  В амбарах " << grainForDisplay << ' '
                  << hammurabi::plural(grainForDisplay,
                                         "бушель", "бушеля", "бушелей")
                  << " пшеницы;\n";
    }

    std::cout << "  Город сейчас занимает " << state.land << ' '
              << hammurabi::plural(state.land, "акр", "акра", "акров") << ";\n";
    std::cout << "  1 акр земли стоит сейчас " << state.pricePerAcre << ' '
              << hammurabi::plural(state.pricePerAcre, "бушель", "бушеля", "бушелей")
              << ".\n";
    std::cout << "\nЧто пожелаешь, повелитель?\n";
}

enum class ReadStatus {
    Ok,
    Quit
};

struct ReadResult {
    ReadStatus status = ReadStatus::Quit;
    long long value = 0;
};

ReadResult readInteger(const std::string& prompt) {
    while (true) {
        std::cout << prompt << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            return {ReadStatus::Quit, 0};
        }

        const std::string text = trim(line);
        if (text.empty()) {
            std::cout << "Ошибка: введите целое число.\n";
            continue;
        }
        if (isQuitWord(text)) {
            return {ReadStatus::Quit, 0};
        }

        long long value = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const auto result = std::from_chars(begin, end, value);
        if (result.ec == std::errc::result_out_of_range) {
            std::cout << "Ошибка: число слишком велико. Попробуйте ещё раз.\n";
            continue;
        }
        if (result.ec != std::errc() || result.ptr != end) {
            std::cout << "Ошибка: это не целое число. Попробуйте ещё раз.\n";
            continue;
        }
        if (value < -kMaxInputValue || value > kMaxInputValue) {
            std::cout << "Ошибка: число выходит за допустимые пределы. "
                         "Попробуйте ещё раз.\n";
            continue;
        }

        return {ReadStatus::Ok, value};
    }
}

bool askSaveChoice() {
    while (true) {
        std::cout << "1 — продолжить предыдущую игру, 2 — начать новую: " << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            // При EOF безопаснее продолжить сохранённую игру, чем затереть её.
            return true;
        }
        const std::string text = trim(line);
        if (text == "1") {
            return true;
        }
        if (text == "2") {
            return false;
        }
        std::cout << "Введите 1 или 2.\n";
    }
}

void saveAndExit(const hammurabi::Game& game, const std::string& path) {
    std::string error;
    if (hammurabi::saveGame(path, game, error)) {
        std::cout << "\nПрогресс сохранён в файл \"" << path << "\".\n";
    } else {
        std::cout << "\nНе удалось сохранить игру: " << error << ".\n";
    }
}

void printFinalResult(const hammurabi::Game& game) {
    const hammurabi::GameState& state = game.state();

    if (state.defeated) {
        std::cout << "\nПравление окончено досрочно.\n";
        std::cout << "Причина: " << state.defeatReason << "\n\n";
        std::cout << "Итоговые ресурсы:\n";
        std::cout << "  Население: " << state.population << ' '
                  << hammurabi::plural(state.population, "человек", "человека", "человек")
                  << ";\n";
        const long long grainForDisplay = static_cast<long long>(state.grain);
        std::cout << "  Пшеница: " << grainForDisplay << ' '
                  << hammurabi::plural(grainForDisplay,
                                         "бушель", "бушеля", "бушелей")
                  << ";\n";
        std::cout << "  Земля: " << state.land << ' '
                  << hammurabi::plural(state.land, "акр", "акра", "акров")
                  << ";\n";
        std::cout << "\nИтоговая оценка не выставляется.\n";
        return;
    }

    const auto score = game.finalScore();
    if (!score) {
        std::cout << "\nИгра завершена, но итоговая оценка недоступна.\n";
        return;
    }

    std::cout << "\nПравление окончено. Вы правили городом 10 лет.\n\n";
    std::cout << "  Среднегодовой процент умерших от голода P = "
              << hammurabi::formatBushels(score->averageStarvationPercent) << "%\n";
    std::cout << "  Количество акров земли на одного жителя L = "
              << hammurabi::formatBushels(score->landPerPerson) << "\n\n";
    std::cout << hammurabi::ratingMessage(score->rating) << "\n";
}

} // namespace

int main() {
    std::cout << "Правитель Египта\n";
    std::cout << "================\n";
    std::cout << "Если пожелаешь прервать правление, введи q — прогресс сохранится.\n";

    const std::string path = savePath();
    const std::uint32_t seed = randomSeed();

    hammurabi::Game game(seed);

    if (hammurabi::saveExists(path)) {
        hammurabi::Game loaded(seed);
        std::string error;
        if (hammurabi::loadGame(path, loaded, error)) {
            std::cout << "\nНайдено сохранение (год " << loaded.state().year
                      << ").\n";
            if (askSaveChoice()) {
                game = loaded;
                std::cout << "Продолжаем предыдущую игру.\n";
            } else {
                game = hammurabi::Game(seed);
                std::string saveError;
                if (hammurabi::saveGame(path, game, saveError)) {
                    std::cout << "Начинаем новую игру. Старое сохранение заменено.\n";
                } else {
                    std::cout << "Начинаем новую игру, но заменить сохранение не удалось: "
                              << saveError << ".\n";
                }
            }
        } else {
            std::cout << "\nСохранение повреждено (" << error
                      << "). Начинаем новую игру.\n";
            hammurabi::removeSave(path);
            game = hammurabi::Game(seed);
            std::string saveError;
            hammurabi::saveGame(path, game, saveError);
        }
    }

    while (!game.state().finished) {
        printReport(game.state());

        bool applied = false;
        while (!applied) {
            hammurabi::Decisions decisions;

            ReadResult buy = readInteger(
                "\nСколько акров земли повелеваешь купить? ");
            if (buy.status == ReadStatus::Quit) {
                saveAndExit(game, path);
                return 0;
            }
            decisions.buyAcres = buy.value;

            ReadResult sell = readInteger(
                "Сколько акров земли повелеваешь продать? ");
            if (sell.status == ReadStatus::Quit) {
                saveAndExit(game, path);
                return 0;
            }
            decisions.sellAcres = sell.value;

            ReadResult food = readInteger(
                "Сколько бушелей пшеницы повелеваешь съесть? ");
            if (food.status == ReadStatus::Quit) {
                saveAndExit(game, path);
                return 0;
            }
            decisions.foodBushels = food.value;

            ReadResult plant = readInteger(
                "Сколько акров земли повелеваешь засеять? ");
            if (plant.status == ReadStatus::Quit) {
                saveAndExit(game, path);
                return 0;
            }
            decisions.plantAcres = plant.value;

            if (!game.validateDecisions(decisions).empty()) {
                printResources(game.state());
                continue;
            }

            if (!game.processRound(decisions)) {
                printResources(game.state());
                continue;
            }
            applied = true;
        }
    }

    printFinalResult(game);
    hammurabi::removeSave(path);
    return 0;
}
