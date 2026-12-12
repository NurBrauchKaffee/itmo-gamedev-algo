#pragma once

#include <cstdint>
#include <optional>
#include <random>
#include <string>

namespace hammurabi {

// Решения игрока за один год. Все значения вводятся целыми числами.
struct Decisions {
    long long buyAcres = 0;
    long long sellAcres = 0;
    long long foodBushels = 0;
    long long plantAcres = 0;
};

// Итоги завершившегося года. Показываются в докладе в начале следующего года.
struct RoundReport {
    int starvationDeaths = 0;
    int arrivals = 0;
    bool plague = false;
    long long harvestTotal = 0;
    int yieldPerAcre = 0;
    double ratsLost = 0.0;
    long long plantedAcres = 0;
};

struct GameState {
    int year = 1;
    int population = 100;
    double grain = 2800.0;
    int land = 1000;
    int pricePerAcre = 0;

    RoundReport lastRound{};
    bool hasLastRound = false;

    long long totalStarvationDeaths = 0;
    double starvationPercentSum = 0.0;
    int completedRounds = 0;

    bool finished = false;
    bool defeated = false;
    std::string defeatReason;
};

enum class Rating {
    Bad,
    Satisfactory,
    Good,
    Excellent
};

struct FinalScore {
    double averageStarvationPercent = 0.0; // P
    double landPerPerson = 0.0;            // L
    Rating rating = Rating::Excellent;
};

// Обёртка над std::mt19937: все случайные величины игры берутся отсюда.
class Random {
public:
    explicit Random(std::uint32_t seed = std::random_device{}());

    int integer(int min, int max);
    double real(double min, double max);

    std::mt19937& engine() { return engine_; }
    const std::mt19937& engine() const { return engine_; }
    void setEngine(const std::mt19937& engine) { engine_ = engine; }

private:
    std::mt19937 engine_;
};

// --- Чистые функции игровой математики (удобно тестировать отдельно) ---

std::string formatBushels(double value);
std::string plural(long long n, const char* one, const char* few, const char* many);

double seedCost(long long acres);
int calculateFed(int population, long long foodBushels);
long long calculateHarvest(long long acres, int yieldPerAcre);
double calculateRatsLoss(double grain, double fraction);
int calculateArrivals(int starvationDeaths, int yieldPerAcre, double grain);
int applyPlague(int population);
double starvationPercent(int deaths, int populationBefore);
bool isFatalStarvation(double percent);
FinalScore calculateFinalScore(const GameState& state);
const char* ratingMessage(Rating rating);

class Game {
public:
    explicit Game(std::uint32_t seed = std::random_device{}());
    Game(GameState state, const std::mt19937& engine);

    const GameState& state() const { return state_; }

    // Возвращает пустую строку, если решения допустимы, иначе текст ошибки.
    std::string validateDecisions(const Decisions& decisions) const;

    // Проверяет решения и, если они допустимы, обрабатывает один год.
    // Возвращает false, если решения недопустимы или игра уже завершена.
    bool processRound(const Decisions& decisions);

    std::optional<FinalScore> finalScore() const;

    const std::mt19937& randomEngine() const { return random_.engine(); }

private:
    void rollPrice();

    GameState state_;
    Random random_;
};

} // namespace hammurabi
