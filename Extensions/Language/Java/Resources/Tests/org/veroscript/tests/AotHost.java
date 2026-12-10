// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.tests;

public final class AotHost {
	public int value;

	public AotHost(int value) {
		this.value = value;
	}

	public AotHost advance(int delta) {
		value += delta;
		return this;
	}
}
