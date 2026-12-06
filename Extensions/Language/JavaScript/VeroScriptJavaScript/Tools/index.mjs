// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import tools from './index.cjs';

export const { version, SourceError, parseSource, transpileSource, transpileProject,
	bindingSpec, generateBindings, applyBindings, bindingCatalog, compileAot, packageLauncher } = tools;
