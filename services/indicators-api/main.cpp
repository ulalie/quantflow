// indicators-api: REST-микросервис расчёта индикаторов на базе quant_core.
// Конфигурация — через переменные окружения (принцип «двенадцати факторов»).
#include <httplib.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "quant/indicators.hpp"
#include "quant/stats.hpp"
#include "quant/tickgen.hpp"

using json = nlohmann::json;

static std::string env(const char* name, const char* def) {
  const char* v = std::getenv(name);
  return v ? v : def;
}

// Единый формат ошибки: {"error": "...", "status": код}
static void fail(httplib::Response& res, int status, const std::string& msg) {
  res.status = status;
  res.set_content(json{{"error", msg}, {"status", status}}.dump(), "application/json");
}

static json compute(const std::vector<double>& p, std::size_t n_sma, std::size_t n_ema, std::size_t n_rsi) {
  return json{{"count", p.size()},
              {"last", p.back()},
              {"sma", {{"window", n_sma}, {"value", quant::sma(p, n_sma).back()}}},
              {"ema", {{"window", n_ema}, {"value", quant::ema(p, n_ema).back()}}},
              {"rsi", {{"period", n_rsi}, {"value", quant::rsi(p, n_rsi)}}},
              {"volatility", quant::volatility(p)},
              {"max_drawdown", quant::max_drawdown(p)}};
}

int main() {
  const int port = std::stoi(env("PORT", "8080"));
  const std::string symbol = env("SYMBOL", "ALFA");
  const unsigned long long seed = std::stoull(env("SEED", "1037"));
  const long long base = std::stoll(env("BASE", "5750"));
  const long long step = std::stoll(env("STEP", "10"));
  const long long interval = std::stoll(env("INTERVAL", "500"));
  const std::string instance = env("HOSTNAME", "local");

  httplib::Server svr;

  // Журнал запросов: метод, путь, код ответа
  svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
    std::printf("%s %s -> %d\n", req.method.c_str(), req.path.c_str(), res.status);
    std::fflush(stdout);
  });

  // 1. Проверка работоспособности (используется балансировщиком и оркестратором)
  svr.Get("/health", [&](const httplib::Request&, httplib::Response& res) {
    res.set_content(json{{"status", "ok"}, {"service", "indicators-api"}, {"instance", instance}}.dump(),
                    "application/json");
  });

  // 2. Расчёт по переданному ряду цен
  svr.Post("/v1/indicators", [](const httplib::Request& req, httplib::Response& res) {
    json body;
    try {
      body = json::parse(req.body);
    } catch (const json::parse_error&) {
      return fail(res, 400, "тело запроса не является корректным JSON");
    }
    if (!body.contains("prices") || !body["prices"].is_array())
      return fail(res, 400, "поле prices обязательно и должно быть массивом");
    std::vector<double> p;
    for (const auto& x : body["prices"]) {
      if (!x.is_number() || x.get<double>() <= 0) return fail(res, 400, "цены должны быть положительными числами");
      p.push_back(x.get<double>());
    }
    const auto n_sma = body.value("sma", 5), n_ema = body.value("ema", 10), n_rsi = body.value("rsi", 14);
    if (n_sma < 1 || n_ema < 1 || n_rsi < 1) return fail(res, 400, "окна должны быть положительными");
    const std::size_t need = static_cast<std::size_t>(std::max({n_sma, n_ema, n_rsi + 1}));
    if (p.size() < need) return fail(res, 422, "ряд короче наибольшего окна: нужно не менее " + std::to_string(need));
    res.set_content(compute(p, n_sma, n_ema, n_rsi).dump(), "application/json");
  });

  // 3. Расчёт по ряду инструмента варианта: GET /v1/series/ALFA?count=1000&sma=6&ema=11&rsi=9
  svr.Get(R"(/v1/series/([A-Z]+))", [&](const httplib::Request& req, httplib::Response& res) {
    if (req.matches[1] != symbol) return fail(res, 404, "инструмент не найден: " + std::string(req.matches[1]));
    auto num = [&](const char* k, long def) {
      return req.has_param(k) ? std::stol(req.get_param_value(k)) : def;
    };
    const long count = num("count", 1000);
    if (count < 30 || count > 100000) return fail(res, 400, "count должен быть в диапазоне 30..100000");
    quant::TickGenerator gen(symbol, seed, base, step, interval);
    std::vector<double> p;
    for (long i = 0; i < count; ++i) p.push_back(static_cast<double>(gen.next().price_cents) / 100.0);
    json out = compute(p, static_cast<std::size_t>(num("sma", 5)), static_cast<std::size_t>(num("ema", 10)),
                       static_cast<std::size_t>(num("rsi", 14)));
    out["symbol"] = symbol;
    res.set_content(out.dump(), "application/json");
  });

  // 4. Статистика логарифмических доходностей ряда инструмента:
  //    GET /v1/series/LIMA/returns?count=1000
  svr.Get(R"(/v1/series/([A-Z]+)/returns)", [&](const httplib::Request& req, httplib::Response& res) {
    if (req.matches[1] != symbol) return fail(res, 404, "инструмент не найден: " + std::string(req.matches[1]));
    const long count = req.has_param("count") ? std::stol(req.get_param_value("count")) : 1000;
    if (count < 30 || count > 100000) return fail(res, 400, "count должен быть в диапазоне 30..100000");

    // Тот же ряд, что и в /v1/series/{symbol}: тот же генератор и те же параметры варианта
    quant::TickGenerator gen(symbol, seed, base, step, interval);
    std::vector<double> p;
    p.reserve(static_cast<std::size_t>(count));
    for (long i = 0; i < count; ++i) p.push_back(static_cast<double>(gen.next().price_cents) / 100.0);

    const std::vector<double> r = quant::log_returns(p);  // count - 1 значений
    long positive = 0;
    double lo = r.front(), hi = r.front();
    for (double x : r) {
      if (x > 0) ++positive;
      lo = std::min(lo, x);
      hi = std::max(hi, x);
    }
    const json out{{"symbol", symbol},
                   {"count", count},
                   {"mean", quant::mean(r)},
                   {"stddev", quant::stddev(r)},  // выборочное СКО — то же, что volatility
                   {"min", lo},
                   {"max", hi},
                   {"positive", positive}};
    res.set_content(out.dump(), "application/json");
  });

  std::printf("indicators-api: инструмент %s, порт %d\n", symbol.c_str(), port);
  std::fflush(stdout);
  svr.listen("0.0.0.0", port);
  return 0;
}