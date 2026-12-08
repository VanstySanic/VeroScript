// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export struct JsonDefault { public: int count=VS::Json::converter<int>::read(VS::Json::from_int(19)); };
