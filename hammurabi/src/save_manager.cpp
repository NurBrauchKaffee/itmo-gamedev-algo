#include "hammurabi/save_manager.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>

namespace hammurabi {

namespace {

constexpr const char* kHeader = "hammurabi-save-v1";
constexpr const char* kTemporarySuffix = ".tmp";

bool parseLongLong(const std::string& text, long long& value) {
    if (text.empty()) {
        return false;
    }
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc() && result.ptr == end;
}

bool parseDouble(const std::string& text, double& value) {
    if (text.empty()) {
        return false;
    }
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    return result.ec == std::errc() && result.ptr == end && std::isfinite(value);
}

bool readInteger(const std::map<std::string, std::string>& values,
                 const std::string& key, long long& value) {
    const auto iterator = values.find(key);
    return iterator != values.end() && parseLongLong(iterator->second, value);
}

bool readDouble(const std::map<std::string, std::string>& values,
                const std::string& key, double& value) {
    const auto iterator = values.find(key);
    return iterator != values.end() && parseDouble(iterator->second, value);
}

bool validState(const GameState& state) {
    if (state.year < 1 || state.year > 10) {
        return false;
    }
    if (state.completedRounds != state.year - 1) {
        return false;
    }
    if (state.population <= 0 || state.population > 1'000'000'000) {
        return false;
    }
    if (!std::isfinite(state.grain) || state.grain < 0.0 || state.grain > 1e12) {
        return false;
    }
    if (state.land < 0 || state.land > 1'000'000'000) {
        return false;
    }
    if (state.pricePerAcre < 17 || state.pricePerAcre > 26) {
        return false;
    }
    if (state.hasLastRound != (state.year > 1)) {
        return false;
    }
    if (state.totalStarvationDeaths < 0) {
        return false;
    }
    if (!std::isfinite(state.starvationPercentSum) || state.starvationPercentSum < 0.0) {
        return false;
    }

    const RoundReport& report = state.lastRound;
    if (report.starvationDeaths < 0 || report.arrivals < 0 || report.arrivals > 50) {
        return false;
    }
    if (!std::isfinite(report.ratsLost) || report.ratsLost < 0.0) {
        return false;
    }
    if (report.harvestTotal < 0 || report.plantedAcres < 0) {
        return false;
    }
    if (state.hasLastRound && (report.yieldPerAcre < 1 || report.yieldPerAcre > 6)) {
        return false;
    }
    return true;
}

} // namespace

bool saveExists(const std::string& path) {
    std::ifstream input(path);
    return input.good();
}

bool saveGame(const std::string& path, const Game& game, std::string& error) {
    error.clear();
    const std::string temporaryPath = path + kTemporarySuffix;

    std::ofstream output(temporaryPath, std::ios::trunc);
    if (!output) {
        error = "не удалось открыть файл для записи";
        return false;
    }

    const GameState& state = game.state();
    output << kHeader << '\n';
    output << "year=" << state.year << '\n';
    output << "population=" << state.population << '\n';
    output << "grain=" << std::setprecision(std::numeric_limits<double>::max_digits10)
           << state.grain << '\n';
    output << "land=" << state.land << '\n';
    output << "price=" << state.pricePerAcre << '\n';
    output << "has_last_round=" << (state.hasLastRound ? 1 : 0) << '\n';
    output << "last_starvation=" << state.lastRound.starvationDeaths << '\n';
    output << "last_arrivals=" << state.lastRound.arrivals << '\n';
    output << "last_plague=" << (state.lastRound.plague ? 1 : 0) << '\n';
    output << "last_harvest=" << state.lastRound.harvestTotal << '\n';
    output << "last_yield=" << state.lastRound.yieldPerAcre << '\n';
    output << "last_rats=" << std::setprecision(std::numeric_limits<double>::max_digits10)
           << state.lastRound.ratsLost << '\n';
    output << "last_planted=" << state.lastRound.plantedAcres << '\n';
    output << "total_starvation_deaths=" << state.totalStarvationDeaths << '\n';
    output << "starvation_percent_sum="
           << std::setprecision(std::numeric_limits<double>::max_digits10)
           << state.starvationPercentSum << '\n';
    output << "completed_rounds=" << state.completedRounds << '\n';
    output << "rng=" << game.randomEngine() << '\n';
    output.close();

    if (!output) {
        error = "ошибка записи файла сохранения";
        std::remove(temporaryPath.c_str());
        return false;
    }

    if (std::rename(temporaryPath.c_str(), path.c_str()) != 0) {
        error = "не удалось заменить файл сохранения";
        std::remove(temporaryPath.c_str());
        return false;
    }
    return true;
}

bool loadGame(const std::string& path, Game& game, std::string& error) {
    error.clear();

    std::ifstream input(path);
    if (!input) {
        error = "файл сохранения не найден или недоступен";
        return false;
    }

    std::string header;
    if (!std::getline(input, header) || header != kHeader) {
        error = "неизвестный формат сохранения";
        return false;
    }

    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos) {
            error = "повреждённая строка сохранения";
            return false;
        }
        const std::string key = line.substr(0, separator);
        if (key.empty() || values.count(key) != 0) {
            error = "повторяющийся или пустой ключ сохранения";
            return false;
        }
        values[key] = line.substr(separator + 1);
    }
    if (!input.eof()) {
        error = "ошибка чтения файла сохранения";
        return false;
    }

    long long year = 0;
    long long population = 0;
    long long land = 0;
    long long price = 0;
    long long hasLastRound = 0;
    long long lastStarvation = 0;
    long long lastArrivals = 0;
    long long lastPlague = 0;
    long long lastHarvest = 0;
    long long lastYield = 0;
    long long lastPlanted = 0;
    long long totalStarvationDeaths = 0;
    long long completedRounds = 0;
    double grain = 0.0;
    double lastRats = 0.0;
    double starvationPercentSum = 0.0;

    if (!readInteger(values, "year", year)
        || !readInteger(values, "population", population)
        || !readDouble(values, "grain", grain)
        || !readInteger(values, "land", land)
        || !readInteger(values, "price", price)
        || !readInteger(values, "has_last_round", hasLastRound)
        || !readInteger(values, "last_starvation", lastStarvation)
        || !readInteger(values, "last_arrivals", lastArrivals)
        || !readInteger(values, "last_plague", lastPlague)
        || !readInteger(values, "last_harvest", lastHarvest)
        || !readInteger(values, "last_yield", lastYield)
        || !readDouble(values, "last_rats", lastRats)
        || !readInteger(values, "last_planted", lastPlanted)
        || !readInteger(values, "total_starvation_deaths", totalStarvationDeaths)
        || !readDouble(values, "starvation_percent_sum", starvationPercentSum)
        || !readInteger(values, "completed_rounds", completedRounds)) {
        error = "в сохранении отсутствуют или повреждены числовые поля";
        return false;
    }

    if (hasLastRound != 0 && hasLastRound != 1) {
        error = "некорректный флаг прошлого раунда";
        return false;
    }
    if (lastPlague != 0 && lastPlague != 1) {
        error = "некорректный флаг чумы";
        return false;
    }

    // Проверяем диапазоны до сужения long long -> int, чтобы повреждённые
    // огромные значения не могли обойти проверку.
    if (year < 1 || year > 10
        || population < 1 || population > 1'000'000'000
        || land < 0 || land > 1'000'000'000
        || price < 17 || price > 26
        || completedRounds < 0 || completedRounds > 9
        || completedRounds != year - 1
        || lastStarvation < 0 || lastStarvation > 1'000'000'000
        || lastArrivals < 0 || lastArrivals > 50
        || lastHarvest < 0 || lastHarvest > 1'000'000'000'000LL
        || lastYield < 0 || lastYield > 6
        || lastPlanted < 0 || lastPlanted > 1'000'000'000'000LL
        || totalStarvationDeaths < 0
        || totalStarvationDeaths > 1'000'000'000'000'000LL) {
        error = "числовые значения сохранения вне допустимых пределов";
        return false;
    }

    const auto rngIterator = values.find("rng");
    if (rngIterator == values.end()) {
        error = "в сохранении отсутствует состояние генератора";
        return false;
    }
    std::mt19937 engine;
    std::istringstream rngInput(rngIterator->second);
    rngInput >> engine;
    if (rngInput.fail()) {
        error = "повреждённое состояние генератора случайных чисел";
        return false;
    }
    rngInput >> std::ws;
    if (!rngInput.eof()) {
        error = "лишние данные в состоянии генератора случайных чисел";
        return false;
    }

    GameState state;
    state.year = static_cast<int>(year);
    state.population = static_cast<int>(population);
    state.grain = grain;
    state.land = static_cast<int>(land);
    state.pricePerAcre = static_cast<int>(price);
    state.hasLastRound = hasLastRound == 1;
    state.lastRound.starvationDeaths = static_cast<int>(lastStarvation);
    state.lastRound.arrivals = static_cast<int>(lastArrivals);
    state.lastRound.plague = lastPlague == 1;
    state.lastRound.harvestTotal = lastHarvest;
    state.lastRound.yieldPerAcre = static_cast<int>(lastYield);
    state.lastRound.ratsLost = lastRats;
    state.lastRound.plantedAcres = lastPlanted;
    state.totalStarvationDeaths = totalStarvationDeaths;
    state.starvationPercentSum = starvationPercentSum;
    state.completedRounds = static_cast<int>(completedRounds);
    state.finished = false;
    state.defeated = false;

    if (!validState(state)) {
        error = "значения в сохранении выходят за допустимые пределы";
        return false;
    }

    game = Game(state, engine);
    return true;
}

bool removeSave(const std::string& path) {
    const std::string temporaryPath = path + kTemporarySuffix;
    std::remove(temporaryPath.c_str());
    return std::remove(path.c_str()) == 0;
}

} // namespace hammurabi
