#include <zstd.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static std::vector<uint8_t> make_http_json_corpus(size_t target_bytes) {
  static constexpr const char kRecord[] =
      "{\"id\":123456,\"service\":\"gateway\",\"route\":\"/v1/users/profile\","
      "\"status\":200,\"headers\":{\"content-type\":\"application/json\","
      "\"cache-control\":\"public, max-age=60\",\"vary\":\"Accept-Encoding\"},"
      "\"payload\":\"The quick brown fox jumps over the lazy dog 0123456789\"},\n";
  const size_t rec_len = std::strlen(kRecord);
  std::vector<uint8_t> out;
  out.reserve(target_bytes + rec_len);
  while (out.size() < target_bytes) {
    out.insert(out.end(), kRecord, kRecord + rec_len);
  }
  out.resize(target_bytes);
  return out;
}

static void run_bench_level(const char* label, int level,
                            const std::vector<uint8_t>& input, int iters) {
  const size_t bound = ZSTD_compressBound(input.size());
  std::vector<uint8_t> compressed(bound);
  std::vector<uint8_t> restored(input.size());

  ZSTD_CCtx* cctx = ZSTD_createCCtx();
  ZSTD_DCtx* dctx = ZSTD_createDCtx();

  // Warmup + roundtrip check
  size_t comp_size = ZSTD_compressCCtx(cctx, compressed.data(), compressed.size(),
                                       input.data(), input.size(), level);
  if (ZSTD_isError(comp_size)) {
    std::fprintf(stderr, "compress failed for level=%d: %s\n", level,
                 ZSTD_getErrorName(comp_size));
    std::exit(1);
  }
  size_t dec_size = ZSTD_decompressDCtx(dctx, restored.data(), restored.size(),
                                        compressed.data(), comp_size);
  if (ZSTD_isError(dec_size) || dec_size != input.size() ||
      std::memcmp(restored.data(), input.data(), input.size()) != 0) {
    std::fprintf(stderr, "roundtrip mismatch for level=%d\n", level);
    std::exit(1);
  }

  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < iters; ++i) {
    comp_size = ZSTD_compressCCtx(cctx, compressed.data(), compressed.size(),
                                  input.data(), input.size(), level);
    if (ZSTD_isError(comp_size)) std::exit(1);
  }
  auto t1 = std::chrono::steady_clock::now();
  const double enc_s = std::chrono::duration<double>(t1 - t0).count();
  const double enc_mbps = (static_cast<double>(input.size()) * iters) / (1024.0 * 1024.0 * enc_s);

  auto d0 = std::chrono::steady_clock::now();
  for (int i = 0; i < iters; ++i) {
    dec_size = ZSTD_decompressDCtx(dctx, restored.data(), restored.size(),
                                   compressed.data(), comp_size);
    if (ZSTD_isError(dec_size)) std::exit(1);
  }
  auto d1 = std::chrono::steady_clock::now();
  const double dec_s = std::chrono::duration<double>(d1 - d0).count();
  const double dec_mbps = (static_cast<double>(input.size()) * iters) / (1024.0 * 1024.0 * dec_s);

  std::printf("%-10s L=%-2d  comp=%6zuB (%.2f%%)  enc=%7.1f MiB/s  dec=%7.1f MiB/s\n",
              label, level, comp_size,
              100.0 * static_cast<double>(comp_size) / static_cast<double>(input.size()),
              enc_mbps, dec_mbps);

  ZSTD_freeDCtx(dctx);
  ZSTD_freeCCtx(cctx);
}

int main(int argc, char** argv) {
  const char* label = argc > 1 ? argv[1] : "zstd";
  const bool check_safety = argc > 2 && std::strcmp(argv[2], "--check-safety") == 0;

  if (!ZSTD_isError(ZSTD_compressBound(static_cast<size_t>(-1)))) {
    std::fprintf(stderr, "overflow check failed!\n");
    return 1;
  }
  if (check_safety) {
    ZSTD_outBuffer ob{nullptr, 16, 0};
    ZSTD_inBuffer ib{nullptr, 16, 0};
    if (!ZSTD_isError(ZSTD_compressStream2(nullptr, &ob, &ib, ZSTD_e_end))) {
      std::fprintf(stderr, "null cctx check failed!\n");
      return 1;
    }
    if (!ZSTD_isError(ZSTD_decompressStream(nullptr, &ob, &ib))) {
      std::fprintf(stderr, "null dstream check failed!\n");
      return 1;
    }
    if (!ZSTD_isError(ZSTD_decompressDCtx(nullptr, nullptr, 16, nullptr, 16))) {
      std::fprintf(stderr, "null dctx check failed!\n");
      return 1;
    }
  }

  const auto corpus = make_http_json_corpus(256 * 1024);
  run_bench_level(label, 1, corpus, 400);
  run_bench_level(label, 3, corpus, 300);
  run_bench_level(label, 6, corpus, 150);
  return 0;
}
