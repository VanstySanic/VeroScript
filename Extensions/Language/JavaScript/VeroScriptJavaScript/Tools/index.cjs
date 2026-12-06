// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

'use strict';

const { version } = require('../package.json');
const { SourceError, parseSource } = require('./frontend.cjs');
const { transpileSource, transpileProject } = require('./transpiler.cjs');
const { bindingSpec, generateBindings, applyBindings, bindingCatalog } = require('./bindgen.cjs');
const { compileAot, packageLauncher } = require('./aot.cjs');

module.exports = { version, SourceError, parseSource, transpileSource, transpileProject,
	bindingSpec, generateBindings, applyBindings, bindingCatalog, compileAot, packageLauncher };
