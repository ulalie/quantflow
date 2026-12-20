// tick-server: TCP-сервер, передающий поток котировок варианта.
// Протокол: текстовые строки "SYMBOL,ts_ms,price_cents,volume\n"; конец потока — строка "END\n".
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "quant/tickgen.hpp"

struct Config {
  int port = 9001;
  std::string symbol = "ALFA";
  unsigned long long seed = 1037;
  long long base = 5750, step = 10, interval = 500;
  long count = 1000;
  int delay_ms = 0;  // задержка между отправками (0 — без задержки)
  int split = 0;
};

// Отправка всего буфера: send() может передать меньше байтов, чем запрошено.
static bool send_all(int fd, const char* data, size_t len) {
  while (len > 0) {
    const ssize_t n = send(fd, data, len, MSG_NOSIGNAL);
    if (n <= 0) return false;
    data += n;
    len -= static_cast<size_t>(n);
  }
  return true;
}

static void serve_client(int fd, Config cfg, std::string peer) {
  quant::TickGenerator gen(cfg.symbol, cfg.seed, cfg.base, cfg.step, cfg.interval);
  char line[128];
  for (long i = 0; i < cfg.count; ++i) {
    const quant::Tick t = gen.next();
    const int len = std::snprintf(line, sizeof line, "%s,%lld,%lld,%lld\n", t.symbol.c_str(),
                                  static_cast<long long>(t.ts_ms), static_cast<long long>(t.price_cents),
                                  static_cast<long long>(t.volume));
      bool ok;
          if (cfg.split > 0 && cfg.split < len) {
            ok = send_all(fd, line, static_cast<size_t>(cfg.split)) &&                    // первые split байт
                 send_all(fd, line + cfg.split, static_cast<size_t>(len - cfg.split));   // остаток строки
          } else {
            ok = send_all(fd, line, static_cast<size_t>(len));                            // целиком, как раньше
          }
          if (!ok) {
            std::printf("клиент %s отключился после %ld котировок\n", peer.c_str(), i);
            close(fd);
            return;
          }
    if (cfg.delay_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(cfg.delay_ms));
  }
  send_all(fd, "END\n", 4);
  close(fd);
  std::printf("клиенту %s передано %ld котировок\n", peer.c_str(), cfg.count);
  std::fflush(stdout);
}

int main(int argc, char** argv) {
  Config cfg;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i], v = argv[i + 1];
    if (k == "--port") cfg.port = std::stoi(v);
    else if (k == "--symbol") cfg.symbol = v;
    else if (k == "--seed") cfg.seed = std::stoull(v);
    else if (k == "--base") cfg.base = std::stoll(v);
    else if (k == "--step") cfg.step = std::stoll(v);
    else if (k == "--interval") cfg.interval = std::stoll(v);
    else if (k == "--count") cfg.count = std::stol(v);
    else if (k == "--delay-ms") cfg.delay_ms = std::stoi(v);
        else if (k == "--split") cfg.split = std::stoi(v);
  }
  std::signal(SIGPIPE, SIG_IGN);

  const int srv = socket(AF_INET, SOCK_STREAM, 0);             // 1. сокет TCP (IPv4)
  if (srv < 0) { std::perror("socket"); return 1; }
  const int yes = 1;
  setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);   // повторный запуск без ожидания TIME_WAIT
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);                      // все интерфейсы: 0.0.0.0
  addr.sin_port = htons(static_cast<uint16_t>(cfg.port));        // порядок байтов — сетевой
  if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0) { std::perror("bind"); return 1; }
  if (listen(srv, 16) < 0) { std::perror("listen"); return 1; }  // 2. очередь входящих соединений
  std::printf("tick-server: %s, порт %d, котировок на клиента %ld\n", cfg.symbol.c_str(), cfg.port, cfg.count);
  std::fflush(stdout);

  for (;;) {
    sockaddr_in cli{};
    socklen_t len = sizeof cli;
    const int fd = accept(srv, reinterpret_cast<sockaddr*>(&cli), &len);  // 3. новое соединение
    if (fd < 0) { std::perror("accept"); continue; }
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &cli.sin_addr, ip, sizeof ip);
    std::string peer = std::string(ip) + ":" + std::to_string(ntohs(cli.sin_port));
    std::thread(serve_client, fd, cfg, peer).detach();           // 4. каждый клиент — в своём потоке
  }
}
