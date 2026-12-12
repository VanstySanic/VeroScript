// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.reactnative;

import com.facebook.react.BaseReactPackage;
import com.facebook.react.bridge.NativeModule;
import com.facebook.react.bridge.ReactApplicationContext;
import com.facebook.react.bridge.ReactContextBaseJavaModule;
import com.facebook.react.module.model.ReactModuleInfo;
import com.facebook.react.module.model.ReactModuleInfoProvider;
import java.util.HashMap;
import java.util.Map;

/**
 * Android React Native package registering the "VeroScriptReactNative" native module
 * and wiring JSI installation and lifecycle invalidation into the C++ bridge.
 */
public final class VeroScriptReactNativePackage extends BaseReactPackage {
	public static final String MODULE_NAME = "VeroScriptReactNative";

	static {
		System.loadLibrary("veroscript_react_native");
	}

	private static native void nativeInstallJsi(long jsiRuntimePointer);
	private static native void nativeInvalidate();

	private static final class VeroScriptReactNativeModule extends ReactContextBaseJavaModule {
		VeroScriptReactNativeModule(ReactApplicationContext context) {
			super(context);
		}

		@Override
		public String getName() {
			return MODULE_NAME;
		}

		@Override
		public void initialize() {
			super.initialize();
			ReactApplicationContext context = getReactApplicationContext();
			if (context != null && context.getJavaScriptContextHolder() != null) {
				long ptr = context.getJavaScriptContextHolder().get();
				if (ptr != 0L) {
					nativeInstallJsi(ptr);
				}
			}
		}

		@Override
		public void invalidate() {
			nativeInvalidate();
			super.invalidate();
		}
	}

	@Override
	public NativeModule getModule(String name, ReactApplicationContext reactContext) {
		if (MODULE_NAME.equals(name)) {
			return new VeroScriptReactNativeModule(reactContext);
		}
		return null;
	}

	@Override
	public ReactModuleInfoProvider getReactModuleInfoProvider() {
		return () -> {
			Map<String, ReactModuleInfo> map = new HashMap<>();
			map.put(
				MODULE_NAME,
				new ReactModuleInfo(
					MODULE_NAME,
					VeroScriptReactNativeModule.class.getName(),
					false,
					true,
					false,
					true
				)
			);
			return map;
		};
	}
}
