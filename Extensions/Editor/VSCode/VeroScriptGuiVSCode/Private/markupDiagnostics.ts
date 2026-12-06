// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

import type { MarkupIssue } from './markup';

export interface NativeMarkupDiagnostic {
	readonly message: string;
	readonly offset: number;
}

function counterpart(issue: MarkupIssue, source: string): NativeMarkupDiagnostic | undefined {
	const [name, openTag] = issue.args;
	// Match specific parser reasons and the position at which the native
	// parser stops. Some local recovery hints have no unambiguous counterpart.
	switch (issue.message) {
		case 'Closing tag {0} does not match {1}.': {
			if (!name || !openTag || name === openTag) return undefined;
			const close = source.slice(issue.start, issue.end);
			if (!close.startsWith(`</${name}`) || !/^[ \t\r\n]*>$/.test(close.slice(name.length + 2))) return undefined;
			return { message: `gui.mismatched_close_tag: ${openTag}`, offset: issue.end - 1 };
		}
		case 'Duplicate attribute: {0}.':
			return name ? { message: `gui.duplicate_attribute: ${name}`, offset: issue.start + name.length } : undefined;
		case 'Expected a quoted value for {0}.':
			return { message: 'gui.quoted_attribute_required', offset: issue.end };
		case 'Only one root element is supported.':
			return { message: 'gui.single_root_required', offset: issue.start };
		case 'Unterminated CDATA section.':
			return { message: 'gui.unclosed_cdata', offset: issue.start };
		case 'Unterminated comment.':
			return { message: 'gui.invalid_comment', offset: issue.start };
		case 'Unterminated processing instruction.':
			return source.startsWith('<?xml', issue.start) ? { message: 'gui.unclosed_xml_declaration', offset: issue.start } : undefined;
		default:
			return undefined;
	}
}

export function distinctMarkupIssues(issues: readonly MarkupIssue[], source: string,
	native: readonly NativeMarkupDiagnostic[]): readonly MarkupIssue[] {
	if (!native.length) return issues;
	const key = ({ message, offset }: NativeMarkupDiagnostic) => `${offset}:${message}`;
	const nativeKeys = new Set(native.map(key));
	return issues.filter(issue => {
		const match = counterpart(issue, source);
		return !match || !nativeKeys.has(key(match));
	});
}
