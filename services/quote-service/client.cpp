#include <grpcpp/grpcpp.h>

#include <chrono>
#include <cstdio>
#include <string>

#include "quant/tickgen.hpp"
#include "quote.grpc.pb.h"

using namespace quant::v1;
using namespace std::chrono;

int main(int argc, char** argv) {
  std::string target = "localhost:50051", symbol = "ALFA";
  int count = 1000, sma = 6, rsi = 9, deadline_ms = 2000, delay_ms = 0, batch = 10;
  long long seed = 1037, base = 5750, step = 10, interval = 500; 
  std::string only = "all";  
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i], v = argv[i + 1];
    if (k == "--target") target = v;
    else if (k == "--symbol") symbol = v;
    else if (k == "--count") count = std::stoi(v);
    else if (k == "--sma") sma = std::stoi(v);
    else if (k == "--rsi") rsi = std::stoi(v);
    else if (k == "--deadline-ms") deadline_ms = std::stoi(v);
    else if (k == "--delay-ms") delay_ms = std::stoi(v);
    else if (k == "--seed") seed = std::stoll(v);
    else if (k == "--base") base = std::stoll(v);
    else if (k == "--step") step = std::stoll(v);
    else if (k == "--interval") interval = std::stoll(v);
    else if (k == "--only") only = v;
    else if (k == "--batch") batch = std::stoi(v);
  }
  auto channel = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
  auto stub = QuoteService::NewStub(channel);

  const auto want = [&](const char* name) { return only == "all" || only == name; };

  if (want("unary")) {  
    grpc::ClientContext ctx;
    ctx.set_deadline(system_clock::now() + milliseconds(deadline_ms));
    IndicatorRequest req;
    req.set_symbol(symbol); req.set_count(count); req.set_sma(sma); req.set_rsi(rsi);
    IndicatorReply rep;
    const grpc::Status st = stub->GetIndicators(&ctx, req, &rep);
    if (!st.ok()) { std::printf("GetIndicators: код %d, %s\n", st.error_code(), st.error_message().c_str()); return 1; }
    std::printf("unary   : %s count=%d last=%.2f sma=%.4f rsi=%.4f (запрос %zu байт)\n", rep.symbol().c_str(),
                rep.count(), rep.last(), rep.sma(), rep.rsi(), req.ByteSizeLong());
  }
  if (want("stream")) {  
    grpc::ClientContext ctx;
    ctx.set_deadline(system_clock::now() + milliseconds(deadline_ms));
    StreamRequest req;
    req.set_symbol(symbol); req.set_count(count); req.set_delay_ms(delay_ms);
    auto reader = stub->StreamTicks(&ctx, req);
    Quote q;
    int n = 0;
    while (reader->Read(&q)) ++n;
    const grpc::Status st = reader->Finish();
    std::printf("stream  : получено %d котировок, статус %d%s\n", n, st.error_code(),
                st.ok() ? " (OK)" : (" (" + st.error_message() + ")").c_str());
  }
  if (want("upload")) {  
    grpc::ClientContext ctx;
    UploadSummary sum;
    auto writer = stub->UploadTicks(&ctx, &sum);
    quant::TickGenerator g(symbol, static_cast<unsigned long long>(seed), base, step, interval);
    for (int i = 0; i < 100; ++i) {
      const auto t = g.next();
      Quote q; q.set_symbol(t.symbol); q.set_ts_ms(t.ts_ms); q.set_price_cents(t.price_cents); q.set_volume(t.volume);
      writer->Write(q);
    }
    writer->WritesDone();
    const grpc::Status st = writer->Finish();
    std::printf("upload  : received=%d min=%.2f max=%.2f mean=%.4f (статус %d)\n", sum.received(), sum.min_price(),
                sum.max_price(), sum.mean_price(), st.error_code());
  }
  if (want("bidi")) {  
    grpc::ClientContext ctx;
    auto stream = stub->LiveIndicators(&ctx);
    quant::TickGenerator g(symbol, static_cast<unsigned long long>(seed), base, step, interval);
    IndicatorReply r;
    for (int i = 0; i < 12; ++i) {
      const auto t = g.next();
      Quote q; q.set_symbol(t.symbol); q.set_price_cents(t.price_cents);
      stream->Write(q);
      stream->Read(&r);
    }
    stream->WritesDone();
    stream->Finish();
    std::printf("bidi    : после %d котировок last=%.2f sma=%.4f rsi=%.4f\n", r.count(), r.last(), r.sma(), r.rsi());
  }
  if (only == "batches") {  
    grpc::ClientContext ctx;
    ctx.set_deadline(system_clock::now() + milliseconds(deadline_ms));
    BatchRequest req;
    req.set_symbol(symbol); req.set_count(count); req.set_batch_size(batch);
    auto reader = stub->StreamBatches(&ctx, req);
    QuoteBatch b;
    int quotes = 0, messages = 0;
    while (reader->Read(&b)) { ++messages; quotes += b.quotes_size(); }
    const grpc::Status st = reader->Finish();
    std::printf("batches : получено %d котировок в %d сообщениях (пакет %d), статус %d%s\n", quotes, messages, batch,
                st.error_code(), st.ok() ? " (OK)" : (" (" + st.error_message() + ")").c_str());
  }
  return 0;
}