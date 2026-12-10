// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#import <Foundation/Foundation.h>
#include "../cpp/VeroScriptMobileBridge.h"

#if __has_include(<ReactCommon/RCTTurboModule.h>)
#import <ReactCommon/RCTTurboModule.h>
#endif

/**
 * iOS native registration anchor for VeroScriptReactNative pure C++ TurboModule.
 * Ensures all live VeroScript sessions are torn down on React Native reload / bridge invalidation.
 */
@interface VeroScriptReactNativeBridgeHost : NSObject
@property (nonatomic, assign, readonly) VeroScript::Mobile::Js::FMobileBridge* bridge;
- (void)invalidate;
@end

@implementation VeroScriptReactNativeBridgeHost
{
	std::unique_ptr<VeroScript::Mobile::Js::FMobileBridge> _bridge;
}

- (instancetype)init
{
	if ((self = [super init]))
	{
		_bridge = std::make_unique<VeroScript::Mobile::Js::FMobileBridge>();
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
