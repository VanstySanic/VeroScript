// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#import <Foundation/Foundation.h>
#include "../cpp/VeroScriptMobileBridge.h"
#include "../cpp/VeroScriptReactNativeTurboModule.h"

#if __has_include(<React/RCTBridgeModule.h>)
#import <React/RCTBridgeModule.h>
#import <React/RCTInvalidating.h>
#define VEROSCRIPT_RN_HAS_RCT_BRIDGE 1
#else
#define VEROSCRIPT_RN_HAS_RCT_BRIDGE 0
#endif

#if __has_include(<ReactCommon/RCTTurboModule.h>)
#import <ReactCommon/RCTTurboModule.h>
#define VEROSCRIPT_RN_HAS_RCT_TURBO 1
#else
#define VEROSCRIPT_RN_HAS_RCT_TURBO 0
#endif

/**
 * iOS native registration anchor for VeroScriptReactNative pure C++ TurboModule.
 * Registers "VeroScriptReactNative" with React Native and ensures all live VeroScript
 * sessions are torn down on React Native reload / bridge invalidation.
 */
@interface VeroScriptReactNative : NSObject
#if VEROSCRIPT_RN_HAS_RCT_BRIDGE
	<RCTBridgeModule, RCTInvalidating>
#endif
@property (nonatomic, assign, readonly) VeroScript::Mobile::Js::FMobileBridge* bridge;
- (void)invalidate;
@end

@implementation VeroScriptReactNative
{
	std::shared_ptr<VeroScript::Mobile::Js::FMobileBridge> _bridge;
}

#if VEROSCRIPT_RN_HAS_RCT_BRIDGE
RCT_EXPORT_MODULE(VeroScriptReactNative)

+ (BOOL)requiresMainQueueSetup
{
	return NO;
}
#endif

- (instancetype)init
{
	if ((self = [super init]))
	{
		_bridge = VeroScript::Mobile::Js::GetOrCreateSharedBridge();
	}
	return self;
}

- (VeroScript::Mobile::Js::FMobileBridge*)bridge
{
	return _bridge.get();
}

- (void)invalidate
{
	if (_bridge)
	{
		_bridge->DestroyAllSessions();
	}
}

- (void)dealloc
{
	[self invalidate];
}

@end

@interface VeroScriptReactNativeBridgeHost : VeroScriptReactNative
@end

@implementation VeroScriptReactNativeBridgeHost
@end
