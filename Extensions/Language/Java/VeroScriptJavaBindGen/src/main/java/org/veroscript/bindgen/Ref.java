// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.bindgen;

/** Opt-in writable script reference for Java host methods. */
public final class Ref<T> {
	public T value;
	public Ref(T value) { this.value = value; }
}
