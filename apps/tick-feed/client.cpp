// tick-client: подключается к tick-server, разбирает поток строк и считает индикаторы.
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "quant/indicators.hpp"
#include "quant/stats.hpp"

int main(int argc, char** argv) {
  std::string host = "127.0.0.1", port = "9001";
  std::size_t n_sma = 6, n_rsi = 9, chunk_size = 4096;
    bool naive = false;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i], v = argv[i + 1];
    if (k == "--host") host = v;
    else if (k == "--port") port = v;
    else if (k == "--sma") n_sma = std::stoul(v);
    else if (k == "--rsi") n_rsi = std::stoul(v);
    else if (k == "--chunk") chunk_size = std::stoul(v);  // размер буфера одного recv
    else if (k == "--naive") naive = (v == "1");
  }
  addrinfo hints{}, *res = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  const int rc = getaddrinfo(host.c_str(), port.c_str(), &hints, &res);  // DNS-разрешение имени
  if (rc != 0) { std::fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc)); return 1; }
  const int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
  const auto t0 = std::chrono::steady_clock::now();
  if (connect(fd, res->ai_addr, res->ai_addrlen) < 0) { std::perror("connect"); return 1; }
  freeaddrinfo(res);

  // TCP передаёт поток байтов без границ сообщений: собираем строки из буфера сами.
  std::string buffer, symbol;
  std::vector<double> prices;
  long reads = 0;
  long long bytes = 0;
  bool finished = false;
  std::vector<char> chunk(chunk_size);
  while (!finished) {
    const ssize_t n = recv(fd, chunk.data(), chunk.size(), 0);
    if (n <= 0) break;
    ++reads;
    bytes += n;
      if (naive) {  // неверно: считаем, что один recv = одно сообщение
        std::string line(chunk.data(), static_cast<size_t>(n));   // всё принятое = "строка"
        if (!line.empty() && line.back() == '\n') line.pop_back();
        if (line == "END") { finished = true; break; }
        std::stringstream ss(line);
        std::string sym, ts, price, vol;
        std::getline(ss, sym, ','); std::getline(ss, ts, ',');
        std::getline(ss, price, ','); std::getline(ss, vol, ',');
        symbol = sym;
        prices.push_back(std::stod(price) / 100.0);
        continue;   // накопительный буфер не используется
      }
    buffer.append(chunk.data(), static_cast<size_t>(n));
    std::size_t pos;
    while ((pos = buffer.find('\n')) != std::string::npos) {
      const std::string line = buffer.substr(0, pos);
      buffer.erase(0, pos + 1);
      if (line == "END") { finished = true; break; }
      std::stringstream ss(line);
      std::string sym, ts, price, vol;
      std::getline(ss, sym, ','); std::getline(ss, ts, ',');
      std::getline(ss, price, ','); std::getline(ss, vol, ',');
      symbol = sym;
      prices.push_back(std::stod(price) / 100.0);
    }
  }
  close(fd);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  if (!finished || prices.size() <= n_rsi) { std::fprintf(stderr, "поток прерван\n"); return 1; }
  std::printf("symbol      %s\n", symbol.c_str());
  std::printf("received    %zu котировок, %lld байт за %ld вызовов recv, %.1f мс\n",
              prices.size(), bytes, reads, ms);
  std::printf("per recv    %.1f байт в среднем (буфер %zu байт)\n",
              static_cast<double>(bytes) / static_cast<double>(reads), chunk_size);
  std::printf("last        %.2f\n", prices.back());
  std::printf("sma(%zu)     %.4f\n", n_sma, quant::sma(prices, n_sma).back());
  std::printf("rsi(%zu)     %.4f\n", n_rsi, quant::rsi(prices, n_rsi));
  return 0;
}
