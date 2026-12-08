// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import * as vscode from 'vscode';
import type { VeroScriptToolsApi } from '../../VeroScriptVSCode/Public/api';

const baseExtensionId = 'VanstySanic.veroscript';

export async function baseExtension(requiredVersion: string): Promise<VeroScriptToolsApi> {
	const extension = vscode.extensions.getExtension<VeroScriptToolsApi>(baseExtensionId);
	if (extension && extension.packageJSON.version !== requiredVersion) {
		throw new Error(vscode.l10n.t('VeroScript GUI requires version {0} of the VeroScript extension. Version {1} is installed.',
			requiredVersion, extension.packageJSON.version));
	}
	const api = extension && (extension.isActive ? extension.exports : await extension.activate());
	if (!api || api.apiVersion !== 1 || typeof api.getToolchain !== 'function') {
		throw new Error(vscode.l10n.t('Install the matching VeroScript extension with tools API 1. Rebuild and reinstall both local extensions together.'));
	}
	return api;
}

export function reportRuntimeError(error: unknown): boolean {
	const extension = vscode.extensions.getExtension<VeroScriptToolsApi>(baseExtensionId);
	return extension?.isActive ? extension.exports?.reportRuntimeError?.(error) ?? false : false;
}
