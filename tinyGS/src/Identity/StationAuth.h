/*
  StationAuth.h - Cryptography of the station identity

  Copyright (C) 2020 -2021 @G4lile0, @gmag12 and @dev_4m1g0

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#ifndef STATION_AUTH_H
#define STATION_AUTH_H

#include <stddef.h>
#include <stdint.h>

// Only depends on mbedTLS, so it can be tested on a computer: see test/host.
// Key agreement: P-256 ECDH and HKDF-SHA256. Messages: HMAC-SHA256 cut to 16 bytes, in base64.
namespace StationAuth
{
  constexpr size_t PRIVATE_KEY_LENGTH = 32;
  constexpr size_t PUBLIC_KEY_LENGTH = 33;         // compressed
  constexpr size_t SERVER_PUBLIC_KEY_LENGTH = 65;  // uncompressed: mbedTLS 2.28 cannot expand a compressed one
  constexpr size_t AUTH_KEY_LENGTH = 32;
  constexpr size_t KEY_ID_SIZE = 17;               // 16 hex digits and terminator
  constexpr size_t TAG_SIZE = 25;                  // 24 base64 characters and terminator
  constexpr size_t SALT_LENGTH = 16;
  constexpr size_t IV_LENGTH = 12;
  constexpr size_t SEAL_LENGTH = 16;               // authentication tag at the end of the encrypted passwords

  typedef int (*RandomSource)(void *context, unsigned char *output, size_t length);

  bool generateKey(uint8_t privateKey[PRIVATE_KEY_LENGTH], RandomSource random);
  bool publicKey(const uint8_t privateKey[PRIVATE_KEY_LENGTH], uint8_t output[PUBLIC_KEY_LENGTH], RandomSource random);
  bool keyId(const uint8_t publicKey[PUBLIC_KEY_LENGTH], char output[KEY_ID_SIZE]);
  bool authKey(const uint8_t privateKey[PRIVATE_KEY_LENGTH], const uint8_t serverPublicKey[SERVER_PUBLIC_KEY_LENGTH],
               uint8_t output[AUTH_KEY_LENGTH], RandomSource random);
  bool hkdfSha256(const uint8_t *salt, size_t saltLength, const uint8_t *input, size_t inputLength,
                  const uint8_t *info, size_t infoLength, uint8_t *output, size_t outputLength);
  // Tag of context + "\n" + text
  bool tag(const uint8_t *key, size_t keyLength, const char *context, const char *text, size_t textLength, char output[TAG_SIZE]);
  // Password sent by the server for this station: AES-256-GCM. The output takes dataLength - SEAL_LENGTH bytes.
  bool decryptPassword(const uint8_t privateKey[PRIVATE_KEY_LENGTH], const uint8_t serverPublicKey[SERVER_PUBLIC_KEY_LENGTH],
                       const uint8_t salt[SALT_LENGTH], const uint8_t iv[IV_LENGTH], const char *additional,
                       const uint8_t *data, size_t dataLength, uint8_t *output, RandomSource random);
}

#endif
