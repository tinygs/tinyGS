/*
  ServerKeyProduction.h - Public key of the production server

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

#ifndef SERVER_KEY_PRODUCTION_H
#define SERVER_KEY_PRODUCTION_H

#include "StationAuth.h"

// P-256, uncompressed. It is public: it only lets a station check and sign for this server.
// First 12 digits of the SHA-256 of its DER (SPKI) form: 3a2039b1b845
static const uint8_t SERVER_PUBLIC_KEY[StationAuth::SERVER_PUBLIC_KEY_LENGTH] = {
  0x04, 0xb0, 0x0b, 0xca, 0xcd, 0x0e, 0xa7, 0xb7, 0x88, 0xdc, 0x0d, 0x27, 0x0b,
  0x85, 0x91, 0x88, 0x9b, 0x7e, 0xf2, 0xac, 0xb7, 0xda, 0xb9, 0x80, 0xcc, 0xd1,
  0x7d, 0x5b, 0x1f, 0x58, 0xcf, 0xb5, 0x61, 0x83, 0x66, 0x9d, 0x73, 0x5a, 0xe2,
  0xb2, 0x57, 0xe0, 0x65, 0x89, 0x6f, 0xfe, 0x96, 0xdf, 0x8d, 0x78, 0xaa, 0x8e,
  0xbe, 0x2d, 0xe2, 0x12, 0xf2, 0x69, 0xbf, 0x12, 0xc5, 0x26, 0x82, 0x56, 0x85,
};

#endif
