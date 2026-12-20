// indicators-api v2: REST-сервис с HTTPS, аутентификацией JWT, ограничением частоты и метриками.
// Каждая возможность включается переменной окружения:
//   TLS_CERT, TLS_KEY      — включить HTTPS (иначе HTTP)
//   JWT_SECRET             — требовать токен Bearer для путей /v1/*
//   RATE_LIMIT_RPS, _BURST — ограничение частоты запросов с одного адреса (алгоритм «ведро токенов»)
#include <httplib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "qsec/jwt.hpp"
#include "quant/indicators.hpp"
#include "quant/stats.hpp"
#include "quant/tickgen.hpp"

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

static std::string env(const char* n, const char* d) { const char* v = std::getenv(n); return v ? v : d; }

static void fail(httplib::Response& res, int status, const std::string& msg) {
  res.status = status;
  res.set_content(json{{"error", msg}, {"status", status}}.dump(), "application/json");
}

// ---------- Ограничение частоты: «ведро токенов» на каждый адрес клиента ----------
class RateLimiter {
 public:
  RateLimiter(double rps, double burst) : rps_(rps), burst_(burst) {}
  bool allow(const std::string& client) {
    std::lock_guard<std::mutex> lock(m_);
    auto& b = buckets_[client];
    const auto now = Clock::now();
    if (b.second.time_since_epoch().count() == 0) b = {burst_, now};         // новое ведро — полное
    const double elapsed = std::chrono::duration<double>(now - b.second).count();
    b.first = std::min(burst_, b.first + elapsed * rps_);                    // пополнение со скоростью rps
    b.second = now;
    if (b.first < 1.0) return false;
    b.first -= 1.0;
    return true;
  }
 private:
  double rps_, burst_;
  std::mutex m_;
  std::map<std::string, std::pair<double, Clock::time_point>> buckets_;
};

// ---------- Метрики в текстовом формате Prometheus ----------
class Metrics {
 public:
  void observe(const std::string& method, const std::string& route, int status, double seconds) {
    std::lock_guard<std::mutex> lock(m_);
    ++requests_[{method, route, status}];
    auto& h = hist_[route];
    if (h.buckets.empty()) h.buckets.assign(kBounds.size(), 0);
    for (std::size_t i = 0; i < kBounds.size(); ++i) if (seconds <= kBounds[i]) ++h.buckets[i];
    h.sum += seconds;
    ++h.count;
  }
  std::string render() {
    std::lock_guard<std::mutex> lock(m_);
    std::ostringstream o;
    o << "# HELP http_requests_total Number of HTTP requests.\n# TYPE http_requests_total counter\n";
    for (const auto& [k, v] : requests_)
      o << "http_requests_total{method=\"" << std::get<0>(k) << "\",route=\"" << std::get<1>(k) << "\",status=\""
        << std::get<2>(k) << "\"} " << v << "\n";
    o << "# HELP http_request_duration_seconds Request latency.\n# TYPE http_request_duration_seconds histogram\n";
    for (const auto& [route, h] : hist_) {
      for (std::size_t i = 0; i < kBounds.size(); ++i)
        o << "http_request_duration_seconds_bucket{route=\"" << route << "\",le=\"" << kBounds[i] << "\"} "
          << h.buckets[i] << "\n";
      o << "http_request_duration_seconds_bucket{route=\"" << route << "\",le=\"+Inf\"} " << h.count << "\n";
      o << "http_request_duration_seconds_sum{route=\"" << route << "\"} " << h.sum << "\n";
      o << "http_request_duration_seconds_count{route=\"" << route << "\"} " << h.count << "\n";
    }
    return o.str();
  }
 private:
  struct Hist { std::vector<unsigned long> buckets; double sum = 0; unsigned long count = 0; };
  const std::vector<double> kBounds{0.001, 0.005, 0.01, 0.05, 0.1, 0.5, 1.0};
  std::mutex m_;
  std::map<std::tuple<std::string, std::string, int>, unsigned long> requests_;
  std::map<std::string, Hist> hist_;
};

static std::string route_of(const std::string& path) {
  if (path == "/health" || path == "/metrics" || path == "/v1/indicators") return path;
  if (path.rfind("/v1/series/", 0) == 0) return "/v1/series/{symbol}";
  return "other";
}

static json compute(const std::vector<double>& p, std::size_t n_sma, std::size_t n_ema, std::size_t n_rsi) {
  return json{{"count", p.size()}, {"last", p.back()},
              {"sma", {{"window", n_sma}, {"value", quant::sma(p, n_sma).back()}}},
              {"ema", {{"window", n_ema}, {"value", quant::ema(p, n_ema).back()}}},
              {"rsi", {{"period", n_rsi}, {"value", quant::rsi(p, n_rsi)}}},
              {"volatility", quant::volatility(p)}, {"max_drawdown", quant::max_drawdown(p)}};
}

static thread_local Clock::time_point g_started;   // время начала обработки запроса в данном потоке

int main() {
  const int port = std::stoi(env("PORT", "8080"));
  const std::string symbol = env("SYMBOL", "ALFA");
  const unsigned long long seed = std::stoull(env("SEED", "1037"));
  const long long base = std::stoll(env("BASE", "5750")), step = std::stoll(env("STEP", "10")),
                  interval = std::stoll(env("INTERVAL", "500"));
  const std::string cert = env("TLS_CERT", ""), key = env("TLS_KEY", ""), jwt_secret = env("JWT_SECRET", "");
  const double rps = std::stod(env("RATE_LIMIT_RPS", "0")), burst = std::stod(env("RATE_LIMIT_BURST", "10"));

  std::unique_ptr<httplib::Server> svr;
  if (!cert.empty() && !key.empty()) svr = std::make_unique<httplib::SSLServer>(cert.c_str(), key.c_str());
  else svr = std::make_unique<httplib::Server>();
  if (!svr->is_valid()) { std::fprintf(stderr, "не удалось загрузить сертификат или ключ\n"); return 1; }

  Metrics metrics;
  RateLimiter limiter(rps, burst);

  // Предварительная обработка: учёт времени, ограничение частоты, проверка токена
  svr->set_pre_routing_handler([&](const httplib::Request& req, httplib::Response& res) {
    g_started = Clock::now();
    if (rps > 0 && !limiter.allow(req.remote_addr)) {
      res.set_header("Retry-After", "1");
      fail(res, 429, "превышена частота запросов");
      return httplib::Server::HandlerResponse::Handled;
    }
    if (!jwt_secret.empty() && req.path.rfind("/v1/", 0) == 0) {
      const std::string h = req.get_header_value("Authorization");
      if (h.rfind("Bearer ", 0) != 0) {
        res.set_header("WWW-Authenticate", "Bearer");
        fail(res, 401, "требуется токен Bearer");
        return httplib::Server::HandlerResponse::Handled;
      }
      std::string why;
      const auto now = std::chrono::duration_cast<std::chrono::seconds>(
                           std::chrono::system_clock::now().time_since_epoch()).count();
      if (!qsec::jwt_verify_hs256(h.substr(7), jwt_secret, now, &why)) {
        fail(res, 401, "токен отклонён: " + why);
        return httplib::Server::HandlerResponse::Handled;
      }
    }
    return httplib::Server::HandlerResponse::Unhandled;
  });

  // Журнал и метрики — после формирования ответа
  svr->set_logger([&](const httplib::Request& req, const httplib::Response& res) {
    const double sec = std::chrono::duration<double>(Clock::now() - g_started).count();
    metrics.observe(req.method, route_of(req.path), res.status, sec);
    std::printf("%s %s -> %d (%.2f мс)\n", req.method.c_str(), req.path.c_str(), res.status, sec * 1000);
    std::fflush(stdout);
  });

  svr->Get("/health", [&](const httplib::Request&, httplib::Response& res) {
    res.set_content(json{{"status", "ok"}, {"service", "indicators-api"}, {"version", "2.0.0"},
                         {"tls", !cert.empty()}, {"auth", !jwt_secret.empty()}}.dump(), "application/json");
  });
  svr->Get("/metrics", [&](const httplib::Request&, httplib::Response& res) {
    res.set_content(metrics.render(), "text/plain; version=0.0.4");
  });
  svr->Post("/v1/indicators", [](const httplib::Request& req, httplib::Response& res) {
    json body;
    try { body = json::parse(req.body); } catch (const json::parse_error&) { return fail(res, 400, "некорректный JSON"); }
    if (!body.contains("prices") || !body["prices"].is_array()) return fail(res, 400, "поле prices обязательно");
    std::vector<double> p;
    for (const auto& x : body["prices"]) {
      if (!x.is_number() || x.get<double>() <= 0) return fail(res, 400, "цены должны быть положительными");
      p.push_back(x.get<double>());
    }
    const int n_sma = body.value("sma", 5), n_ema = body.value("ema", 10), n_rsi = body.value("rsi", 14);
    if (n_sma < 1 || n_ema < 1 || n_rsi < 1) return fail(res, 400, "окна должны быть положительными");
    if (p.size() < static_cast<std::size_t>(std::max({n_sma, n_ema, n_rsi + 1}))) return fail(res, 422, "ряд короче окна");
    res.set_content(compute(p, n_sma, n_ema, n_rsi).dump(), "application/json");
  });
  svr->Get(R"(/v1/series/([A-Z]+))", [&](const httplib::Request& req, httplib::Response& res) {
    if (req.matches[1] != symbol) return fail(res, 404, "инструмент не найден");
    auto num = [&](const char* k, long d) { return req.has_param(k) ? std::stol(req.get_param_value(k)) : d; };
    const long count = num("count", 1000);
    if (count < 30 || count > 100000) return fail(res, 400, "count вне диапазона 30..100000");
    quant::TickGenerator gen(symbol, seed, base, step, interval);
    std::vector<double> p;
    for (long i = 0; i < count; ++i) p.push_back(gen.next().price_cents / 100.0);
    json out = compute(p, num("sma", 5), num("ema", 10), num("rsi", 14));
    out["symbol"] = symbol;
    res.set_content(out.dump(), "application/json");
  });

  std::printf("indicators-api 2.0: %s, порт %d, TLS %s, JWT %s, лимит %.1f запр./с\n", symbol.c_str(), port,
              cert.empty() ? "выкл" : "вкл", jwt_secret.empty() ? "выкл" : "вкл", rps);
  std::fflush(stdout);
  svr->listen("0.0.0.0", port);
  return 0;
}
