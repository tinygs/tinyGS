/*
  StationAuth.cpp - Cryptography of the station identity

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

#include "StationAuth.h"
#include <stdio.h>
#include <string.h>
#include <mbedtls/base64.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/version.h>

// mbedTLS 4 (Arduino 4, used by the S3) only has the PSA API for these operations, and the
// mbedTLS 2.28 of Arduino 2 (ESP32 and C3) comes without it.
#ifndef STATION_AUTH_USE_PSA
#define STATION_AUTH_USE_PSA (MBEDTLS_VERSION_MAJOR >= 4)
#endif

#if STATION_AUTH_USE_PSA
#include <psa/crypto.h>
#else
#include <mbedtls/ecdh.h>
#include <mbedtls/ecp.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#endif

namespace
{
  constexpr size_t HASH_LENGTH = 32;
  constexpr size_t SECRET_LENGTH = 32;
  constexpr size_t TAG_LENGTH = 16;
  constexpr size_t POINT_LENGTH = StationAuth::SERVER_PUBLIC_KEY_LENGTH; // uncompressed: 0x04, X, Y
  constexpr size_t CIPHER_KEY_LENGTH = 32;
  const char AUTH_INFO[] = "tinygs auth v1";
  const char PASSWORD_INFO[] = "tinygs nmc v1";

#if STATION_AUTH_USE_PSA
  // Volatile key, destroyed at the end of the operation
  struct Key
  {
    psa_key_id_t id = PSA_KEY_ID_NULL;

    bool import(psa_key_type_t type, psa_algorithm_t algorithm, psa_key_usage_t usage, const uint8_t *data, size_t length)
    {
      psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
      psa_set_key_type(&attributes, type);
      psa_set_key_algorithm(&attributes, algorithm);
      psa_set_key_usage_flags(&attributes, usage);
      return psa_crypto_init() == PSA_SUCCESS && psa_import_key(&attributes, data, length, &id) == PSA_SUCCESS;
    }
    bool importPrivate(const uint8_t *privateKey)
    {
      return import(PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1), PSA_ALG_ECDH, PSA_KEY_USAGE_DERIVE,
                    privateKey, StationAuth::PRIVATE_KEY_LENGTH);
    }
    ~Key()
    {
      psa_destroy_key(id);
    }
  };

  bool sha256(const uint8_t *data, size_t length, uint8_t output[HASH_LENGTH])
  {
    size_t written = 0;
    return psa_crypto_init() == PSA_SUCCESS &&
           psa_hash_compute(PSA_ALG_SHA_256, data, length, output, HASH_LENGTH, &written) == PSA_SUCCESS;
  }

  bool hmac(const uint8_t *key, size_t keyLength, const uint8_t *const pieces[], const size_t lengths[], size_t count,
            uint8_t output[HASH_LENGTH])
  {
    const psa_algorithm_t algorithm = PSA_ALG_HMAC(PSA_ALG_SHA_256);
    Key hmacKey;
    psa_mac_operation_t operation = PSA_MAC_OPERATION_INIT;
    size_t written = 0;
    bool ok = hmacKey.import(PSA_KEY_TYPE_HMAC, algorithm, PSA_KEY_USAGE_SIGN_MESSAGE, key, keyLength) &&
              psa_mac_sign_setup(&operation, hmacKey.id, algorithm) == PSA_SUCCESS;
    for (size_t i = 0; ok && i < count; i++)
      ok = lengths[i] == 0 || psa_mac_update(&operation, pieces[i], lengths[i]) == PSA_SUCCESS;
    ok = ok && psa_mac_sign_finish(&operation, output, HASH_LENGTH, &written) == PSA_SUCCESS;
    psa_mac_abort(&operation);
    return ok;
  }

  bool isValidPrivate(const uint8_t *privateKey)
  {
    Key key;
    return key.importPrivate(privateKey);
  }

  bool publicPoint(const uint8_t *privateKey, uint8_t output[POINT_LENGTH], StationAuth::RandomSource)
  {
    Key key;
    size_t length = 0;
    return key.importPrivate(privateKey) &&
           psa_export_public_key(key.id, output, POINT_LENGTH, &length) == PSA_SUCCESS && length == POINT_LENGTH;
  }

  // Also checks that the point belongs to the curve
  bool sharedSecret(const uint8_t *privateKey, const uint8_t point[POINT_LENGTH], uint8_t output[SECRET_LENGTH], StationAuth::RandomSource)
  {
    Key key;
    size_t length = 0;
    return key.importPrivate(privateKey) &&
           psa_raw_key_agreement(PSA_ALG_ECDH, key.id, point, POINT_LENGTH, output, SECRET_LENGTH, &length) == PSA_SUCCESS &&
           length == SECRET_LENGTH;
  }

  bool decrypt(const uint8_t key[CIPHER_KEY_LENGTH], const uint8_t *iv, const uint8_t *additional, size_t additionalLength,
               const uint8_t *data, size_t dataLength, uint8_t *output)
  {
    Key cipherKey;
    size_t length = 0;
    return cipherKey.import(PSA_KEY_TYPE_AES, PSA_ALG_GCM, PSA_KEY_USAGE_DECRYPT, key, CIPHER_KEY_LENGTH) &&
           psa_aead_decrypt(cipherKey.id, PSA_ALG_GCM, iv, StationAuth::IV_LENGTH, additional, additionalLength, data, dataLength,
                            output, dataLength - StationAuth::SEAL_LENGTH, &length) == PSA_SUCCESS &&
           length == dataLength - StationAuth::SEAL_LENGTH;
  }
#else
  // P-256 group with the numbers of one operation
  struct Curve
  {
    mbedtls_ecp_group group;
    mbedtls_mpi secret;
    mbedtls_mpi shared;
    mbedtls_ecp_point point;

    Curve()
    {
      mbedtls_ecp_group_init(&group);
      mbedtls_mpi_init(&secret);
      mbedtls_mpi_init(&shared);
      mbedtls_ecp_point_init(&point);
    }
    ~Curve()
    {
      mbedtls_ecp_point_free(&point);
      mbedtls_mpi_free(&shared);
      mbedtls_mpi_free(&secret);
      mbedtls_ecp_group_free(&group);
    }
    bool load(const uint8_t *privateKey)
    {
      return mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
             mbedtls_mpi_read_binary(&secret, privateKey, StationAuth::PRIVATE_KEY_LENGTH) == 0 &&
             mbedtls_ecp_check_privkey(&group, &secret) == 0;
    }
  };

  bool sha256(const uint8_t *data, size_t length, uint8_t output[HASH_LENGTH])
  {
    return mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), data, length, output) == 0;
  }

  bool hmac(const uint8_t *key, size_t keyLength, const uint8_t *const pieces[], const size_t lengths[], size_t count,
            uint8_t output[HASH_LENGTH])
  {
    mbedtls_md_context_t context;
    mbedtls_md_init(&context);
    bool ok = mbedtls_md_setup(&context, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) == 0 &&
              mbedtls_md_hmac_starts(&context, key, keyLength) == 0;
    for (size_t i = 0; ok && i < count; i++)
      ok = lengths[i] == 0 || mbedtls_md_hmac_update(&context, pieces[i], lengths[i]) == 0;
    ok = ok && mbedtls_md_hmac_finish(&context, output) == 0;
    mbedtls_md_free(&context);
    return ok;
  }

  bool isValidPrivate(const uint8_t *privateKey)
  {
    Curve curve;
    return curve.load(privateKey);
  }

  bool publicPoint(const uint8_t *privateKey, uint8_t output[POINT_LENGTH], StationAuth::RandomSource random)
  {
    Curve curve;
    size_t length = 0;
    return curve.load(privateKey) &&
           mbedtls_ecp_mul(&curve.group, &curve.point, &curve.secret, &curve.group.G, random, nullptr) == 0 &&
           mbedtls_ecp_point_write_binary(&curve.group, &curve.point, MBEDTLS_ECP_PF_UNCOMPRESSED, &length, output, POINT_LENGTH) == 0 &&
           length == POINT_LENGTH;
  }

  bool sharedSecret(const uint8_t *privateKey, const uint8_t point[POINT_LENGTH], uint8_t output[SECRET_LENGTH], StationAuth::RandomSource random)
  {
    Curve curve;
    return curve.load(privateKey) &&
           mbedtls_ecp_point_read_binary(&curve.group, &curve.point, point, POINT_LENGTH) == 0 &&
           mbedtls_ecp_check_pubkey(&curve.group, &curve.point) == 0 &&
           mbedtls_ecdh_compute_shared(&curve.group, &curve.shared, &curve.point, &curve.secret, random, nullptr) == 0 &&
           mbedtls_mpi_write_binary(&curve.shared, output, SECRET_LENGTH) == 0;
  }

  bool decrypt(const uint8_t key[CIPHER_KEY_LENGTH], const uint8_t *iv, const uint8_t *additional, size_t additionalLength,
               const uint8_t *data, size_t dataLength, uint8_t *output)
  {
    const size_t length = dataLength - StationAuth::SEAL_LENGTH;
    mbedtls_gcm_context context;
    mbedtls_gcm_init(&context);
    const bool ok = mbedtls_gcm_setkey(&context, MBEDTLS_CIPHER_ID_AES, key, CIPHER_KEY_LENGTH * 8) == 0 &&
                    mbedtls_gcm_auth_decrypt(&context, length, iv, StationAuth::IV_LENGTH, additional, additionalLength,
                                             data + length, StationAuth::SEAL_LENGTH, data, output) == 0;
    mbedtls_gcm_free(&context);
    return ok;
  }
#endif

  void compress(const uint8_t point[POINT_LENGTH], uint8_t output[StationAuth::PUBLIC_KEY_LENGTH])
  {
    output[0] = 0x02 | (point[POINT_LENGTH - 1] & 1);
    memcpy(output + 1, point + 1, StationAuth::PUBLIC_KEY_LENGTH - 1);
  }
}

bool StationAuth::generateKey(uint8_t privateKey[PRIVATE_KEY_LENGTH], RandomSource random)
{
  // Any number from 1 to the order of the curve is a valid key: practically always the first one
  for (int i = 0; i < 4; i++)
    if (random(nullptr, privateKey, PRIVATE_KEY_LENGTH) == 0 && isValidPrivate(privateKey))
      return true;
  return false;
}

bool StationAuth::publicKey(const uint8_t privateKey[PRIVATE_KEY_LENGTH], uint8_t output[PUBLIC_KEY_LENGTH], RandomSource random)
{
  uint8_t point[POINT_LENGTH];
  if (!publicPoint(privateKey, point, random))
    return false;
  compress(point, output);
  return true;
}

bool StationAuth::keyId(const uint8_t publicKey[PUBLIC_KEY_LENGTH], char output[KEY_ID_SIZE])
{
  uint8_t hash[HASH_LENGTH];
  if (!sha256(publicKey, PUBLIC_KEY_LENGTH, hash))
    return false;
  for (size_t i = 0; i < (KEY_ID_SIZE - 1) / 2; i++)
    snprintf(output + 2 * i, 3, "%02x", hash[i]);
  return true;
}

bool StationAuth::hkdfSha256(const uint8_t *salt, size_t saltLength, const uint8_t *input, size_t inputLength,
                             const uint8_t *info, size_t infoLength, uint8_t *output, size_t outputLength)
{
  if (outputLength > 255 * HASH_LENGTH)
    return false;

  // RFC 5869: without salt, the key is a block of zeros
  const uint8_t noSalt[HASH_LENGTH] = {0};
  uint8_t pseudoRandomKey[HASH_LENGTH];
  uint8_t block[HASH_LENGTH];
  const uint8_t *const extractPieces[] = {input};
  const size_t extractLengths[] = {inputLength};
  bool ok = hmac(saltLength ? salt : noSalt, saltLength ? saltLength : HASH_LENGTH, extractPieces, extractLengths, 1, pseudoRandomKey);

  size_t done = 0;
  for (uint8_t counter = 1; ok && done < outputLength; counter++)
  {
    const uint8_t *const pieces[] = {block, info, &counter};
    const size_t lengths[] = {counter == 1 ? 0 : HASH_LENGTH, infoLength, 1};
    ok = hmac(pseudoRandomKey, HASH_LENGTH, pieces, lengths, 3, block);
    if (ok)
    {
      const size_t part = outputLength - done < HASH_LENGTH ? outputLength - done : HASH_LENGTH;
      memcpy(output + done, block, part);
      done += part;
    }
  }
  mbedtls_platform_zeroize(pseudoRandomKey, sizeof(pseudoRandomKey));
  mbedtls_platform_zeroize(block, sizeof(block));
  return ok;
}

bool StationAuth::authKey(const uint8_t privateKey[PRIVATE_KEY_LENGTH], const uint8_t serverPublicKey[SERVER_PUBLIC_KEY_LENGTH],
                          uint8_t output[AUTH_KEY_LENGTH], RandomSource random)
{
  // salt = SHA-256(station public key || server public key), both compressed
  uint8_t keys[2 * PUBLIC_KEY_LENGTH];
  uint8_t salt[HASH_LENGTH];
  if (!publicKey(privateKey, keys, random))
    return false;
  compress(serverPublicKey, keys + PUBLIC_KEY_LENGTH);
  if (!sha256(keys, sizeof(keys), salt))
    return false;

  uint8_t shared[SECRET_LENGTH];
  bool ok = sharedSecret(privateKey, serverPublicKey, shared, random) &&
            hkdfSha256(salt, sizeof(salt), shared, sizeof(shared), reinterpret_cast<const uint8_t *>(AUTH_INFO),
                       sizeof(AUTH_INFO) - 1, output, AUTH_KEY_LENGTH);
  mbedtls_platform_zeroize(shared, sizeof(shared));
  return ok;
}

bool StationAuth::tag(const uint8_t *key, size_t keyLength, const char *context, const char *text, size_t textLength, char output[TAG_SIZE])
{
  const uint8_t newLine = '\n';
  const uint8_t *const pieces[] = {reinterpret_cast<const uint8_t *>(context), &newLine, reinterpret_cast<const uint8_t *>(text)};
  const size_t lengths[] = {strlen(context), 1, textLength};
  uint8_t hash[HASH_LENGTH];
  size_t length = 0;
  return hmac(key, keyLength, pieces, lengths, 3, hash) &&
         mbedtls_base64_encode(reinterpret_cast<unsigned char *>(output), TAG_SIZE, &length, hash, TAG_LENGTH) == 0;
}

bool StationAuth::decryptPassword(const uint8_t privateKey[PRIVATE_KEY_LENGTH], const uint8_t serverPublicKey[SERVER_PUBLIC_KEY_LENGTH],
                                  const uint8_t salt[SALT_LENGTH], const uint8_t iv[IV_LENGTH], const char *additional,
                                  const uint8_t *data, size_t dataLength, uint8_t *output, RandomSource random)
{
  if (dataLength <= SEAL_LENGTH)
    return false;
  uint8_t shared[SECRET_LENGTH];
  uint8_t key[CIPHER_KEY_LENGTH];
  const bool ok = sharedSecret(privateKey, serverPublicKey, shared, random) &&
                  hkdfSha256(salt, SALT_LENGTH, shared, sizeof(shared), reinterpret_cast<const uint8_t *>(PASSWORD_INFO),
                             sizeof(PASSWORD_INFO) - 1, key, sizeof(key)) &&
                  decrypt(key, iv, reinterpret_cast<const uint8_t *>(additional), strlen(additional), data, dataLength, output);
  mbedtls_platform_zeroize(shared, sizeof(shared));
  mbedtls_platform_zeroize(key, sizeof(key));
  return ok;
}
