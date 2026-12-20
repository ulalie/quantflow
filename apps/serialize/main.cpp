// serialize-bench: сравнение JSON и Protocol Buffers на котировках варианта.
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include <nlohmann/json.hpp>

#include "quant/tickgen.hpp"
#include "tick.pb.h"
#include <google/protobuf/unknown_field_set.h>

using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
  std::string symbol = "ALFA";
  unsigned long long seed = 1037;
  long long base = 5750, step = 10, interval = 500;
  long count = 1000;
  std::string read_path;  // --read ФАЙЛ: разобрать сохранённый ticks.pb текущей схемой
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i], v = argv[i + 1];
    if (k == "--symbol") symbol = v;
    else if (k == "--seed") seed = std::stoull(v);
    else if (k == "--base") base = std::stoll(v);
    else if (k == "--step") step = std::stoll(v);
    else if (k == "--interval") interval = std::stoll(v);
    else if (k == "--count") count = std::stol(v);
    else if (k == "--read") read_path = v;
  }

  if (!read_path.empty()) {
    std::ifstream in(read_path, std::ios::binary);
    const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    quant::v1::TickBatch b;
    const bool ok = b.ParseFromString(data);
    long long vol_sum = 0;
    long with_venue = 0, with_unknown = 0;
    for (const auto& t : b.ticks()) {
      vol_sum += t.volume();
      if (!t.venue().empty()) ++with_venue;
      if (t.GetReflection()->GetUnknownFields(t).field_count() > 0) ++with_unknown;
    }
    std::printf("file             %s (%zu байт)\n", read_path.c_str(), data.size());
    std::printf("parse ok         %s\n", ok ? "yes" : "no");
    std::printf("ticks            %d\n", b.ticks_size());
    std::printf("venue non-empty  %ld\n", with_venue);
    std::printf("volume sum       %lld\n", vol_sum);
    std::printf("unknown fields   %ld котировок\n", with_unknown);
    for (int i = 0; i < b.ticks_size() && i < 3; ++i) {
      const auto& t = b.ticks(i);
      std::printf("tick[%d]          symbol=%s ts_ms=%lld price_cents=%lld volume=%lld venue=\"%s\"",
                  i, t.symbol().c_str(), static_cast<long long>(t.ts_ms()),
                  static_cast<long long>(t.price_cents()), static_cast<long long>(t.volume()), t.venue().c_str());
      const auto& u = t.GetReflection()->GetUnknownFields(t);
      for (int j = 0; j < u.field_count(); ++j)
        if (u.field(j).type() == google::protobuf::UnknownField::TYPE_VARINT)
          std::printf(" [неизвестное поле %d = %llu]", u.field(j).number(),
                      static_cast<unsigned long long>(u.field(j).varint()));
      std::printf("\n");
    }
    return ok ? 0 : 1;
  }
  quant::TickGenerator gen(symbol, seed, base, step, interval);
  nlohmann::json arr = nlohmann::json::array();
  quant::v1::TickBatch batch;
  for (long i = 0; i < count; ++i) {
    const quant::Tick t = gen.next();
    arr.push_back({{"symbol", t.symbol}, {"ts_ms", t.ts_ms}, {"price_cents", t.price_cents}, {"volume", t.volume}});
    auto* pt = batch.add_ticks();
    pt->set_symbol(t.symbol);
    pt->set_ts_ms(t.ts_ms);
    pt->set_price_cents(t.price_cents);
    pt->set_volume(t.volume);
    pt->set_venue("LOCAL");
  }

  auto t0 = Clock::now();
  const std::string json_text = arr.dump();
  auto t1 = Clock::now();
  std::string pb_bytes;
  batch.SerializeToString(&pb_bytes);
  auto t2 = Clock::now();

  const auto parsed_json = nlohmann::json::parse(json_text);
  auto t3 = Clock::now();
  quant::v1::TickBatch parsed_pb;
  parsed_pb.ParseFromString(pb_bytes);
  auto t4 = Clock::now();

  const bool same = parsed_json.size() == static_cast<size_t>(parsed_pb.ticks_size()) &&
                    parsed_json.back()["price_cents"].get<long long>() == parsed_pb.ticks(count - 1).price_cents();
  auto us = [](auto a, auto b) { return std::chrono::duration<double, std::micro>(b - a).count(); };
  std::printf("ticks            %ld\n", count);
  std::printf("json   bytes     %zu\n", json_text.size());
  std::printf("proto  bytes     %zu\n", pb_bytes.size());
  std::printf("ratio  json/pb   %.2f\n", static_cast<double>(json_text.size()) / pb_bytes.size());
  std::printf("encode json/pb   %.0f / %.0f мкс\n", us(t0, t1), us(t1, t2));
  std::printf("decode json/pb   %.0f / %.0f мкс\n", us(t2, t3), us(t3, t4));
  std::printf("roundtrip ok     %s\n", same ? "yes" : "no");

  // Первая котировка в виде байтов protobuf — для ручного разбора в лабораторной работе
  quant::v1::Tick first = batch.ticks(0);
  std::string one;
  first.SerializeToString(&one);
  std::printf("first tick hex   ");
  for (unsigned char c : one) std::printf("%02x ", c);
  std::printf("(%zu байт)\n", one.size());
  std::ofstream("ticks.json") << json_text;
  std::ofstream("ticks.pb", std::ios::binary) << pb_bytes;
  return 0;
}