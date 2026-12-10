// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
package org.veroscript.bindgen;

import java.lang.annotation.ElementType;
import java.lang.annotation.Retention;
import java.lang.annotation.RetentionPolicy;
import java.lang.annotation.Target;

/** Excludes a declaration from both generated catalogs and live Java registration. */
@Retention(RetentionPolicy.RUNTIME)
@Target({ElementType.TYPE, ElementType.CONSTRUCTOR, ElementType.METHOD, ElementType.FIELD})
public @interface ScriptIgnore {}
