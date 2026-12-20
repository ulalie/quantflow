// signal-api: торговое решение по правилу варианта на базе quant_core.
// Все параметры варианта — только из переменных окружения: в исходном тексте их нет.
#include <httplib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "quant/indicators.hpp"
#include "quant/tickgen.hpp"

using json = nlohmann::json;

// Обязательная переменная окружения: без неё сервис не запускается
static std::string require_env(const char* name) {
  const char* v = std::getenv(name);
  if (!v || !*v) throw std::runtime_error(std::string("не задана переменная окружения ") + name);
  return v;
}

static std::string env_or(const char* name, const char* def) {
  const char* v = std::getenv(name);
  return (v && *v) ? v : def;
}

static void fail(httplib::Response& res, int status, const std::string& msg) {
  res.status = status;
  res.set_content(json{{"error", msg}, {"status", status}}.dump(), "application/json");
}

struct Config {
  std::string symbol;
  unsigned long long seed;
  long long base, step, interval;
  std::size_t n_sma, n_rsi;
  double rsi_low, rsi_high;
  long count;
  int port;
  std::string instance;
};

static Config load_config() {
  Config c;
  c.symbol = require_env("SYMBOL");
  c.seed = std::stoull(require_env("SEED"));
  c.base = std::stoll(require_env("BASE"));
  c.step = std::stoll(require_env("STEP"));
  c.interval = std::stoll(require_env("INTERVAL"));
  c.n_sma = std::stoul(require_env("SMA"));
  c.n_rsi = std::stoul(require_env("RSI"));
  c.rsi_low = std::stod(require_env("RSI_LOW"));
  c.rsi_high = std::stod(require_env("RSI_HIGH"));
  c.count = std::stol(require_env("SIGNAL_COUNT"));
  c.port = std::stoi(env_or("PORT", "8080"));        // порт контейнера — не параметр варианта
  c.instance = env_or("HOSTNAME", "local");          // имя контейнера, задаёт Docker
  if (c.n_sma < 1 || c.n_rsi < 1) throw std::runtime_error("SMA и RSI должны быть положительными");
  if (c.rsi_low >= c.rsi_high) throw std::runtime_error("RSI_LOW должен быть меньше RSI_HIGH");
  if (c.count < static_cast<long>(std::max(c.n_sma, c.n_rsi + 1)))
    throw std::runtime_error("SIGNAL_COUNT короче наибольшего окна");
  return c;
}

// Правило варианта: buy — rsi ниже нижнего порога, sell — выше верхнего, иначе hold;
// trend — up, если последняя цена выше скользящего среднего, иначе down.
static json signal(const Config& c) {
  quant::TickGenerator gen(c.symbol, c.seed, c.base, c.step, c.interval);
  std::vector<double> p;
  p.reserve(static_cast<std::size_t>(c.count));
  for (long i = 0; i < c.count; ++i) p.push_back(static_cast<double>(gen.next().price_cents) / 100.0);

  const double last = p.back();
  const double sma = quant::sma(p, c.n_sma).back();
  const double rsi = quant::rsi(p, c.n_rsi);
  const std::string decision = rsi < c.rsi_low ? "buy" : (rsi > c.rsi_high ? "sell" : "hold");
  const std::string trend = last > sma ? "up" : "down";

  return json{{"symbol", c.symbol},     {"count", c.count},       {"last", last},
              {"sma", sma},             {"rsi", rsi},             {"rsi_low", c.rsi_low},
              {"rsi_high", c.rsi_high}, {"trend", trend},         {"decision", decision},
              {"instance", c.instance}};
}

int main() {
  Config cfg;
  try {
    cfg = load_config();
  } catch (const std::exception& e) {
    std::fprintf(stderr, "signal-api: ошибка конфигурации: %s\n", e.what());
    return 1;
  }

  httplib::Server svr;
  svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
    std::printf("%s %s -> %d\n", req.method.c_str(), req.path.c_str(), res.status);
    std::fflush(stdout);
  });

  // Проверка состояния: используется HEALTHCHECK образа, compose и шлюзом
  svr.Get("/health", [&](const httplib::Request&, httplib::Response& res) {
    res.set_content(json{{"status", "ok"}, {"service", "signal-api"}, {"instance", cfg.instance}}.dump(),
                    "application/json");
  });

  // Торговое решение: GET /v1/signal/LIMA
  svr.Get(R"(/v1/signal/([A-Za-z]+))", [&](const httplib::Request& req, httplib::Response& res) {
    if (req.matches[1] != cfg.symbol)
      return fail(res, 404, "инструмент не найден: " + std::string(req.matches[1]));
    res.set_content(signal(cfg).dump(), "application/json");
  });

  std::printf("signal-api: инструмент %s, ряд %ld, sma %zu, rsi %zu, пороги %.0f/%.0f, порт %d\n",
              cfg.symbol.c_str(), cfg.count, cfg.n_sma, cfg.n_rsi, cfg.rsi_low, cfg.rsi_high, cfg.port);
  std::fflush(stdout);
  svr.listen("0.0.0.0", cfg.port);
  return 0;
}
