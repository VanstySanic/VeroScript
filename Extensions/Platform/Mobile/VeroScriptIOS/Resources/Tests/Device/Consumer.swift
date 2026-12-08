// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import VeroScriptIOS

let configuration = VSMConfiguration()
configuration.stdlibDirectory = "/"
precondition(!configuration.enableP2P)
configuration.enableP2P = true
print(configuration.enableP2P)
