// quote-server: gRPC-сервис котировок с четырьмя типами вызовов.
#include <grpcpp/grpcpp.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "quant/indicators.hpp"
#include "quant/stats.hpp"
#include "quant/tickgen.hpp"
#include "quote.grpc.pb.h"

using grpc::ServerContext;
using grpc::Status;
using grpc::StatusCode;
using namespace quant::v1;

static std::string env(const char* n, const char* d) { const char* v = std::getenv(n); return v ? v : d; }

class QuoteServiceImpl final : public QuoteService::Service {
 public:
  QuoteServiceImpl()
      : symbol_(env("SYMBOL", "ALFA")), seed_(std::stoull(env("SEED", "1037"))),
        base_(std::stoll(env("BASE", "5750"))), step_(std::stoll(env("STEP", "10"))),
        interval_(std::stoll(env("INTERVAL", "500"))) {}

  Status GetIndicators(ServerContext*, const IndicatorRequest* req, IndicatorReply* rep) override {
    if (req->symbol() != symbol_) return Status(StatusCode::NOT_FOUND, "неизвестный инструмент " + req->symbol());
    if (req->count() <= req->rsi() || req->sma() < 1 || req->rsi() < 1 || req->count() < req->sma())
      return Status(StatusCode::INVALID_ARGUMENT, "count должен превышать окна sma и rsi");
    quant::TickGenerator g(symbol_, seed_, base_, step_, interval_);
    std::vector<double> p;
    for (int i = 0; i < req->count(); ++i) p.push_back(g.next().price_cents / 100.0);
    rep->set_symbol(symbol_);
    rep->set_count(req->count());
    rep->set_last(p.back());
    rep->set_sma(quant::sma(p, req->sma()).back());
    rep->set_rsi(quant::rsi(p, req->rsi()));
    return Status::OK;
  }

  Status StreamTicks(ServerContext* ctx, const StreamRequest* req, grpc::ServerWriter<Quote>* w) override {
    quant::TickGenerator g(symbol_, seed_, base_, step_, interval_);
    for (int i = 0; i < req->count(); ++i) {
      if (ctx->IsCancelled()) return Status(StatusCode::CANCELLED, "клиент отменил вызов");
      const auto t = g.next();
      Quote q;
      q.set_symbol(t.symbol); q.set_ts_ms(t.ts_ms); q.set_price_cents(t.price_cents); q.set_volume(t.volume);
      if (!w->Write(q)) break;
      if (req->delay_ms() > 0) std::this_thread::sleep_for(std::chrono::milliseconds(req->delay_ms()));
    }
    return Status::OK;
  }

  Status UploadTicks(ServerContext*, grpc::ServerReader<Quote>* r, UploadSummary* s) override {
    Quote q;
    std::vector<double> p;
    while (r->Read(&q)) p.push_back(q.price_cents() / 100.0);
    if (p.empty()) return Status(StatusCode::INVALID_ARGUMENT, "пустой поток");
    s->set_received(static_cast<int>(p.size()));
    s->set_min_price(*std::min_element(p.begin(), p.end()));
    s->set_max_price(*std::max_element(p.begin(), p.end()));
    s->set_mean_price(quant::mean(p));
    return Status::OK;
  }

  Status LiveIndicators(ServerContext*, grpc::ServerReaderWriter<IndicatorReply, Quote>* s) override {
    Quote q;
    std::vector<double> p;
    const int n_sma = std::stoi(env("SMA", "6")), n_rsi = std::stoi(env("RSI", "9"));
    while (s->Read(&q)) {
      p.push_back(q.price_cents() / 100.0);
      IndicatorReply r;
      r.set_symbol(q.symbol()); r.set_count(static_cast<int>(p.size())); r.set_last(p.back());
      if (static_cast<int>(p.size()) >= n_sma) r.set_sma(quant::sma(p, n_sma).back());
      if (static_cast<int>(p.size()) > n_rsi) r.set_rsi(quant::rsi(p, n_rsi));
      s->Write(r);
    }
    return Status::OK;
  }

  Status StreamBatches(ServerContext* ctx, const BatchRequest* req, grpc::ServerWriter<QuoteBatch>* w) override {
    if (req->symbol() != symbol_) return Status(StatusCode::NOT_FOUND, "неизвестный инструмент " + req->symbol());
    if (req->count() < 1 || req->batch_size() < 1)
      return Status(StatusCode::INVALID_ARGUMENT, "count и batch_size должны быть положительными");
    quant::TickGenerator g(symbol_, seed_, base_, step_, interval_);
    QuoteBatch batch;
    for (int i = 0; i < req->count(); ++i) {
      const auto t = g.next();
      Quote* q = batch.add_quotes();
      q->set_symbol(t.symbol); q->set_ts_ms(t.ts_ms); q->set_price_cents(t.price_cents); q->set_volume(t.volume);
      if (batch.quotes_size() == req->batch_size()) {  // пакет заполнен — отправляем
        if (ctx->IsCancelled()) return Status(StatusCode::CANCELLED, "клиент отменил вызов");
        if (!w->Write(batch)) return Status(StatusCode::CANCELLED, "поток закрыт клиентом");
        batch.Clear();
      }
    }
    if (batch.quotes_size() > 0 && !w->Write(batch))  // остаток — последним сообщением
      return Status(StatusCode::CANCELLED, "поток закрыт клиентом");
    return Status::OK;
  }

 private:
  std::string symbol_;
  unsigned long long seed_;
  long long base_, step_, interval_;
};

int main() {
  const std::string addr = "0.0.0.0:" + env("PORT", "50051");
  QuoteServiceImpl service;
  grpc::ServerBuilder builder;
  builder.AddListeningPort(addr, grpc::InsecureServerCredentials());
  builder.RegisterService(&service);
  std::unique_ptr<grpc::Server> server(builder.BuildAndStart());
  std::printf("quote-server слушает %s\n", addr.c_str());
  std::fflush(stdout);
  server->Wait();
  return 0;
}