// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#import <UIKit/UIKit.h>
#import "VeroScriptIOS.h"

static NSDictionary* CheckPeerExchange(NSURL* Script, VSMEngine* DefaultEngine, VSMConfiguration* Configuration)
{
	NSError* Error = nil;
	NSData* Probe = [@"void main(){VS::P2P::make_peer_options();}" dataUsingEncoding:NSUTF8StringEncoding];
	VSMExecutionResult* Default = [DefaultEngine executeSource:Probe fileLabel:@"/veroscript/p2p-default.vs" error:&Error];
	if (Configuration.enableP2P || !Default || Default.success)
	{
		return @{@"passed": @NO, @"error": @"P2P bindings must be disabled by default"};
	}

	Configuration.enableP2P = YES;
	Configuration.timeoutMilliseconds = 15000;
	Error = nil;
	VSMEngine* Engine = [[VSMEngine alloc] initWithConfiguration:Configuration error:&Error];
	if (!Engine)
	{
		return @{@"passed": @NO, @"error": Error.localizedDescription ?: @"P2P opt-in failed"};
	}
	// Each call opens a fresh worker session. Both peers close in PeerExchange.vs.
	Configuration.enableP2P = NO;
	NSMutableData* Source = [[NSData dataWithContentsOfURL:Script] mutableCopy];
	if (!Source)
	{
		return @{@"passed": @NO, @"error": @"PeerExchange.vs is unavailable"};
	}
	NSString* Entry = @"\nint main(){\n"
	    @"assert(VS::Network::parse_url(\"https://localhost:8443/\").port() == 8443);\n"
	    @"return p2p_round_trip(\"datachannel\", \"datachannel\");\n}\n";
	[Source appendData:[Entry dataUsingEncoding:NSUTF8StringEncoding]];
	for (NSUInteger Attempt = 0; Attempt < 2; ++Attempt)
	{
		Error = nil;
		VSMExecutionResult* Result = [Engine executeSource:Source fileLabel:@"/veroscript/PeerExchange.vs" error:&Error];
		if (!Result.success || Result.exitCode != 0)
		{
			NSString* Diagnostics = [[NSString alloc] initWithData:Result.diagnosticsUTF8 ?: [NSData data]
				encoding:NSUTF8StringEncoding];
			return @{@"passed": @NO, @"attempt": @(Attempt + 1), @"exitCode": @(Result.exitCode),
				@"error": Result.errorMessage ?: Error.localizedDescription ?: @"P2P round trip failed",
				@"diagnostics": Diagnostics ?: @""};
		}
	}
	return nil;
}

static NSDictionary* CheckApplication()
{
	NSBundle* Bundle = NSBundle.mainBundle;
	VSMConfiguration* Configuration = [VSMConfiguration new];
	NSURL* StandardLibrary = [Bundle URLForResource:@"stdlib" withExtension:nil];
	if (!StandardLibrary)
	{
		return @{@"passed": @NO, @"error": @"standard library missing"};
	}
	Configuration.stdlibDirectory = StandardLibrary.path;
	Configuration.timeoutMilliseconds = 5000;
	NSError* Error = nil;
	VSMEngine* Engine = [[VSMEngine alloc] initWithConfiguration:Configuration error:&Error];
	if (!Engine)
	{
		return @{@"passed": @NO, @"error": Error.localizedDescription ?: @"engine unavailable"};
	}
	NSData* Expected = [@"mobile application\n" dataUsingEncoding:NSUTF8StringEncoding];
	for (NSString* Extension in @[@"vsapp", @"vspk"])
	{
		NSURL* Input = [Bundle URLForResource:@"application" withExtension:Extension];
		NSData* Bytes = Input ? [NSData dataWithContentsOfURL:Input] : nil;
		if (!Bytes)
		{
			return @{@"passed": @NO, @"input": Extension, @"error": @"fixture missing"};
		}
		VSMExecutionResult* Result = [Engine executePackage:Bytes fileLabel:[@"/veroscript/application." stringByAppendingString:Extension] error:&Error];
		if (!Result.success || Result.exitCode != 0 || ![Result.outputUTF8 isEqualToData:Expected])
		{
			return @{@"passed": @NO, @"input": Extension, @"error": Result.errorMessage ?: Error.localizedDescription ?: @"unexpected execution result"};
		}
	}
	const unsigned char BrokenZIP[22] = {'P', 'K', 3, 4};
	VSMExecutionResult* Invalid = [Engine executePackage:[NSData dataWithBytes:BrokenZIP length:sizeof(BrokenZIP)]
	    fileLabel:@"/veroscript/invalid.vsapp" error:&Error];
	NSString* Diagnostic = Invalid.errorMessage ?: Error.localizedDescription ?: @"";
	if (Invalid.success || ![Diagnostic containsString:@"archive-format"])
	{
		return @{@"passed": @NO, @"error": @"malformed ZIP diagnostic missing", @"observed": Diagnostic};
	}
	NSMutableArray<NSString*>* Checks = [@[@"cli-zip", @"core-image", @"invalid-zip"] mutableCopy];
	NSURL* PeerScript = [Bundle URLForResource:@"PeerExchange" withExtension:@"vs"];
	if (PeerScript)
	{
		if (NSDictionary* Failure = CheckPeerExchange(PeerScript, Engine, Configuration))
		{
			return Failure;
		}
		[Checks addObjectsFromArray:@[@"p2p-default-off", @"p2p-text-binary", @"p2p-reopen"]];
	}
	return @{@"passed": @YES, @"checks": Checks};
}

@interface SmokeDelegate : UIResponder <UIApplicationDelegate>
@property(nonatomic, strong) UIWindow* window;
@property(nonatomic) BOOL didStart;
@end

@implementation SmokeDelegate
- (BOOL)application:(UIApplication*)Application didFinishLaunchingWithOptions:(NSDictionary*)Options
{
	(void)Application;
	(void)Options;
	self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
	self.window.rootViewController = [UIViewController new];
	[self.window makeKeyAndVisible];
	return YES;
}

- (void)applicationDidBecomeActive:(UIApplication*)Application
{
	(void)Application;
	if (self.didStart) return;
	self.didStart = YES;
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		NSURL* Documents = [[NSFileManager defaultManager] URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask].firstObject;
		NSData* Report = [NSJSONSerialization dataWithJSONObject:CheckApplication() options:0 error:nullptr];
		[Report writeToURL:[Documents URLByAppendingPathComponent:@"acceptance.json"] atomically:YES];
	});
}
@end

int main(int Argc, char** Argv)
{
	@autoreleasepool
	{
		return UIApplicationMain(Argc, Argv, nil, NSStringFromClass(SmokeDelegate.class));
	}
}
