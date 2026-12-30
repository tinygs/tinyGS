// Test of tinyGS/src/Identity/StationAuth.cpp on a computer. Needs mbedTLS (2.28 or 3.x):
//   g++ -std=c++11 -Wall -Wextra test/host/station_auth_test.cpp tinyGS/src/Identity/StationAuth.cpp -lmbedcrypto -o station_auth_test
// Add -DSTATION_AUTH_USE_PSA=1 to test the variant of mbedTLS 4 with a 3.x library.
// The keys are throwaway examples of the server documentation. HKDF vectors: RFC 5869.
#include "../../tinyGS/src/Identity/StationAuth.h"
#include <stdio.h>
#include <string.h>
#include <random>
#include <string>
#include <vector>

using namespace StationAuth;
static int failures = 0;

static void check(const char *name, bool ok)
{
  printf("%s  %s\n", ok ? "ok  " : "FAIL", name);
  if (!ok)
    failures++;
}

static std::vector<uint8_t> hex(const std::string &text)
{
  std::vector<uint8_t> bytes;
  for (size_t i = 0; i < text.size(); i += 2)
    bytes.push_back(static_cast<uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
  return bytes;
}

static int hostRandom(void *, unsigned char *output, size_t length)
{
  static std::random_device device;
  for (size_t i = 0; i < length; i++)
    output[i] = static_cast<unsigned char>(device());
  return 0;
}

static int brokenRandom(void *, unsigned char *, size_t) { return -1; }

static void hkdf(const char *name, const char *ikm, const char *salt, const char *info, const char *okm)
{
  const std::vector<uint8_t> i = hex(ikm), s = hex(salt), f = hex(info), expected = hex(okm);
  std::vector<uint8_t> output(expected.size());
  check(name, hkdfSha256(s.data(), s.size(), i.data(), i.size(), f.data(), f.size(), output.data(), output.size()) && output == expected);
}

int main()
{
  hkdf("RFC 5869 case 1", "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b", "000102030405060708090a0b0c", "f0f1f2f3f4f5f6f7f8f9",
       "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865");
  hkdf("RFC 5869 case 3, no salt nor info", "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b", "", "",
       "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8");

  const std::vector<uint8_t> station = hex("3054fd3de3d9550e34e0e32d5683464c1ed4f4c4e06b51bda558c40bcee2216a");
  const std::vector<uint8_t> server = hex("046a6616aaa7a28385285c386e106255b466a9409424a8d32111b6faa7ca5cb80d2c177bca5cc57c393a8b38defa368f7d4e364e423822e951d835abeb2925b70f");
  uint8_t pub[PUBLIC_KEY_LENGTH], key[AUTH_KEY_LENGTH];
  char kid[KEY_ID_SIZE], text[TAG_SIZE];

  check("public key", publicKey(station.data(), pub, hostRandom) &&
        std::vector<uint8_t>(pub, pub + sizeof(pub)) == hex("033208a267dfb64a64e97a8c5df7acda270c50171ecda8828b6ab9e0c0ea011490"));
  check("key id", keyId(pub, kid) && !strcmp(kid, "fdb9494c191181da"));
  check("authentication key", authKey(station.data(), server.data(), key, hostRandom) &&
        std::vector<uint8_t>(key, key + sizeof(key)) == hex("01e34d3d0fed5cd204b06a2f92d9d7e3a0e5b9839e12f6ffc5325d6e07037f80"));

  std::string body = "{\"v\":1,\"user\":\"1234567\",\"station\":\"Test_Station\",\"mac\":\"AABBCCDDEE01\","
                     "\"pub\":\"AzIIomfftkpk6XqMXfes2icMUBcezaiCi2q54MDqARSQ\",\"kid\":\"fdb9494c191181da\",\"bc\":3,\"mc\":7";
  const char *password = "example-password";
  check("proof", tag(reinterpret_cast<const uint8_t *>(password), strlen(password), "station-key", body.data(), body.size(), text) &&
        !strcmp(text, "IR+Q3iP0T3WUdDmroFmHBQ=="));
  body += std::string(",\"proof\":\"") + text + "\"";
  check("signature", tag(key, sizeof(key), "POST /v3/station-key", body.data(), body.size(), text) && !strcmp(text, "1e2rscP50gk7BObXSzTm0w=="));

  // Password sent by the server
  const std::vector<uint8_t> salt = hex("000102030405060708090a0b0c0d0e0f"), iv = hex("202122232425262728292a2b");
  const std::vector<uint8_t> data = hex("da4ae78db8c36ac43ce577d71f4c5ae4cef9793662c5d0409a7b14040c147378");
  const char *additional = "tinygs nmc v1\n1234567\nAABBCCDDEE01\nfdb9494c191181da\n7";
  uint8_t clear[32] = {0};
  const auto decrypt = [&](const char *extra, const std::vector<uint8_t> &sealed) {
    return decryptPassword(station.data(), server.data(), salt.data(), iv.data(), extra, sealed.data(), sealed.size(), clear, hostRandom);
  };
  check("password", decrypt(additional, data) && !strcmp(reinterpret_cast<const char *>(clear), "new-password-123"));
  check("password of another version", !decrypt("tinygs nmc v1\n1234567\nAABBCCDDEE01\nfdb9494c191181da\n8", data));
  std::vector<uint8_t> altered = data;
  altered[3] ^= 1;
  check("altered password", !decrypt(additional, altered));
  check("password too short", !decrypt(additional, std::vector<uint8_t>(data.end() - 16, data.end())));

  uint8_t first[PRIVATE_KEY_LENGTH], second[PRIVATE_KEY_LENGTH];
  check("new keys are valid and different", generateKey(first, hostRandom) && generateKey(second, hostRandom) &&
        memcmp(first, second, sizeof(first)) && publicKey(first, pub, hostRandom) && authKey(second, server.data(), key, hostRandom));
  check("no key without random numbers", !generateKey(first, brokenRandom));

  std::vector<uint8_t> wrong = server;
  wrong[64] ^= 2;
  check("server key outside the curve", !authKey(station.data(), wrong.data(), key, hostRandom));
  const std::vector<uint8_t> zero(PRIVATE_KEY_LENGTH, 0);
  check("private key zero", !publicKey(zero.data(), pub, hostRandom));

  printf("%s\n", failures ? "FAILED" : "all passed");
  return failures ? 1 : 0;
}
