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

// Each environment has its own key. A build without TEST_API is for production.
#if TEST_API==1
#include "ServerKeyTest.h"
#else
#include "ServerKeyProduction.h"
#endif

#define STATION_IDENTITY_ENABLED 1

#endif
