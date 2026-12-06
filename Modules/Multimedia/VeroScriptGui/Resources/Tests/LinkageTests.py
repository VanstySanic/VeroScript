# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

"""Check that shipped binaries keep GUI script code and Core in their owning targets."""

import argparse
from pathlib import Path


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--adapter', type=Path, required=True)
	parser.add_argument('--host', type=Path, action='append', required=True)
	args = parser.parse_args()
	gui_markers = (b'VS.Gui.__NativeWidget', b'gui.invalid_script_value', b'veroscript.gui.contract')
	core_markers = (b'compile processor factory returned null', b'compile dependency is outside the processor scope')
	adapter = args.adapter.read_bytes()
	for marker in gui_markers:
		if marker not in adapter:
			raise AssertionError(f'{args.adapter} did not link its GUI implementation: {marker!r}')
	for marker in core_markers:
		if marker in adapter:
			raise AssertionError(f'{args.adapter} embeds the host Core: {marker!r}')
	for host in args.host:
		binary = host.read_bytes()
		for marker in gui_markers:
			if marker in binary:
				raise AssertionError(f'{host} embeds GUI script code: {marker!r}')
	print('The GUI adapter and desktop hosts keep separate implementation code')


if __name__ == '__main__':
	main()
