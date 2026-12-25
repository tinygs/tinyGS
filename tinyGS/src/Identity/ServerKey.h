/*
  ServerKey.h - Public key of the server for the station identity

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

#ifndef SERVER_KEY_H
#define SERVER_KEY_H

#include "StationAuth.h"

// P-256 public key of the server, uncompressed. Each environment has its own.
#if TEST_API==1
#define STATION_IDENTITY_ENABLED 1
static const uint8_t SERVER_PUBLIC_KEY[StationAuth::SERVER_PUBLIC_KEY_LENGTH] = {
  0x04, 0x28, 0x64, 0x53, 0x9b, 0x02, 0x60, 0x9b, 0xa1, 0xd2, 0xcc, 0x46, 0xe9,
  0x5d, 0x50, 0xe0, 0xd8, 0x1c, 0xcd, 0x0f, 0x2a, 0x91, 0x96, 0x9f, 0x20, 0xad,
  0xaa, 0x91, 0x63, 0x6d, 0x07, 0xf9, 0xcb, 0x9c, 0xe7, 0x76, 0x49, 0xea, 0x38,
  0x57, 0x9e, 0xae, 0x22, 0xc4, 0xd3, 0xb0, 0xc2, 0x78, 0x2c, 0x9e, 0xf2, 0xa1,
  0xed, 0x6f, 0xe2, 0x04, 0x22, 0x37, 0x2a, 0xb5, 0xb6, 0x7f, 0x66, 0x36, 0xdb,
};
#else
// The production server has no key yet. Until it is added here the station neither signs nor registers.
#define STATION_IDENTITY_ENABLED 0
static const uint8_t SERVER_PUBLIC_KEY[StationAuth::SERVER_PUBLIC_KEY_LENGTH] = {0};
#endif

#endif
