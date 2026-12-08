# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

# Activate the x64-hosted ARM64 MSVC tools and target INCLUDE/LIB before configuring.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR ARM64)
set(CMAKE_C_COMPILER cl)
set(CMAKE_CXX_COMPILER cl)
