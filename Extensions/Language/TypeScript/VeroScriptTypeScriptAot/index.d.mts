// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

export interface AotOptions { generator: string; timeout?: number }
export declare function emitTypeScript(scriptPath: string, options: AotOptions): string;
