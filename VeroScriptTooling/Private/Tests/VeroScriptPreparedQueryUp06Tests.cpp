// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Processing/VeroScriptProcessingSession.h"
#include "Processing/VeroScriptSourceMetadataIO.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptAst.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptPath.h"
#include "VeroScriptProgramPreparation.h"
#include "VeroScriptScriptCompileExtensions.h"
#include "VeroScriptTooling.h"
#include "VeroScriptWorkspace.h"
#include "../Internal/VeroScriptPreparedQuery.h"
#include "../Internal/VeroScriptPreparedQuerySession.h"
#include "../Internal/VeroScriptToolingCompile.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{
	using namespace VeroScript;
	using namespace VeroScript::Tooling;
	using namespace VeroScript::Tooling::Detail;

	int Fail(const char* Message)
	{
		std::cerr << "VeroScriptPreparedQueryUp06Tests: " << Message << '\n';
		return EXIT_FAILURE;
	}

	bool Expect(const bool Condition, const char* Message)
	{
		return Condition ? true : (Fail(Message), false);
	}

	std::unique_ptr<FProgram> LoadSimpleProgram(const std::string_view Source, const std::string_view Label)
	{
		VeroScriptModuleLoader Loader("");
		Loader.SetBuildPreprocessLineMaps(true);
		return Loader.LoadSourceModule(Source, Label);
	}

	struct FMockTaskState
	{
		std::atomic<int> CloseCount{0};
		std::atomic<int> MatchCount{0};
		std::thread::id OwnerThread;
		std::atomic<bool> bClosedOnWrongThread{false};
		bool bCloseSucceeds = true;
		bool bMatches = true;
		bool bThrowOnMatch = false;
		std::function<void()> OnMatch;
		std::function<void()> OnClose;
	};

	class FMockExtensionTask final : public IScriptCompileExtensionTask
	{
	public:
		FMockExtensionTask(std::shared_ptr<FMockTaskState> InState, FCompileProcessingOptions InOptions)
			: State(std::move(InState)), Options(std::move(InOptions))
		{
			State->OwnerThread = std::this_thread::get_id();
		}

		const FCompileProcessingOptions& GetProcessingOptions() const override
		{
			return Options;
		}

		bool Close(std::vector<FScriptError>& Diagnostics) override
		{
			if (std::this_thread::get_id() != State->OwnerThread)
			{
				State->bClosedOnWrongThread.store(true);
			}
			State->CloseCount.fetch_add(1);
			if (State->OnClose)
			{
				State->OnClose();
			}
			if (!State->bCloseSucceeds)
			{
				FScriptError Error;
				Error.Message = "mock task close failed";
				Diagnostics.push_back(std::move(Error));
				return false;
			}
			return true;
		}

		bool MatchesPreparedProgram(const FPreparedProgram&, const IHostBindingCatalog*) override
		{
			State->MatchCount.fetch_add(1);
			if (State->OnMatch)
			{
				State->OnMatch();
			}
			if (State->bThrowOnMatch)
			{
				throw std::runtime_error("mock match failure");
			}
			return State->bMatches;
		}

	private:
		std::shared_ptr<FMockTaskState> State;
		FCompileProcessingOptions Options;
	};

	std::shared_ptr<FSourceMetadataSnapshot> MutableMetadata(FProgram& Program)
	{
		auto Copy = std::make_shared<FSourceMetadataSnapshot>(*Program.SourceMetadata);
		Program.SourceMetadata = Copy;
		return Copy;
	}

	std::unique_ptr<FProgram> LoadWithTask(
		const std::string_view Source,
		const std::string_view Label,
		const std::shared_ptr<FMockTaskState>& TaskState,
		const bool bCacheable = true,
		const std::string& Fingerprint = "mock-ext-v1",
		const std::shared_ptr<const FCompileProcessorRegistry>& Registry = nullptr)
	{
		auto Program = LoadSimpleProgram(Source, Label);
		if (!Program) return nullptr;
		FCompileProcessingOptions Options;
		Options.bCacheable = bCacheable;
		Options.ImplementationFingerprint = Fingerprint;
		Options.Registry = Registry;
		if (Program->CompileProcessingSession)
		{
			Program->CompileProcessingSession->Options = Options;
		}
		Program->ScriptCompileExtensionTask = std::make_shared<FMockExtensionTask>(TaskState, std::move(Options));
		return Program;
	}

	// =========================================================================
	// J11: Streaming vs-pqs-v3 key (4 MiB / 8 MiB / 9 MiB, short paths,
	//      262,143..262,145 metadata nodes, exact line-map differentiation)
	// =========================================================================
	bool TestJ11StreamingKey()
	{
		// 1. 4 MiB & 8 MiB boundaries (minus 1, exact, plus 1) + old 32-byte reservation boundary
		constexpr std::size_t FourMiB = 4u * 1024u * 1024u;
		constexpr std::size_t EightMiB = 8u * 1024u * 1024u;
		const std::vector<std::size_t> TargetSizes = {
			FourMiB - 33u, FourMiB - 32u, FourMiB - 31u,
			FourMiB - 1u, FourMiB, FourMiB + 1u,
			EightMiB - 1u, EightMiB, EightMiB + 1u
		};

		for (const std::size_t TargetSize : TargetSizes)
		{
			auto Program = LoadSimpleProgram("int f(){return 1;}", "j11-boundary.vs");
			if (!Expect(Program != nullptr, "J11: load boundary base program")) return false;
			const auto* RawDoc = Program->SourceMetadata->FindDocument("j11-boundary.vs:raw");
			if (!Expect(RawDoc != nullptr, "J11: find raw doc")) return false;

			// Pad raw document text to exact target boundary size.
			auto Meta = MutableMetadata(*Program);
			auto& MutableDocs = Meta->Documents;
			for (auto& Doc : MutableDocs)
			{
				if (Doc.Id == "j11-boundary.vs:raw")
				{
					if (Doc.Text.size() < TargetSize)
					{
						Doc.Text.append(TargetSize - Doc.Text.size(), ' ');
					}
				}
			}

			std::array<std::uint8_t, 32> DigestA{}, DigestB{};
			EPreparedQuerySkipReason Skip = EPreparedQuerySkipReason::None;
			if (!Expect(FPreparedQuerySession::ComputeExactKeyDigest(*Program, {}, {}, {}, {}, nullptr, DigestA, &Skip) &&
			            Skip == EPreparedQuerySkipReason::None,
			        "J11: streaming key succeeds at 4 MiB / 8 MiB boundary"))
			{
				return false;
			}
			// Flip one byte near the end and confirm digest changes.
			for (auto& Doc : MutableDocs)
			{
				if (Doc.Id == "j11-boundary.vs:raw" && !Doc.Text.empty())
				{
					Doc.Text.back() = '\t';
				}
			}
			if (!Expect(FPreparedQuerySession::ComputeExactKeyDigest(*Program, {}, {}, {}, {}, nullptr, DigestB, &Skip) &&
			            DigestA != DigestB,
			        "J11: streaming key detects single-byte change at boundary end"))
			{
				return false;
			}
		}

		// 2. 9 MiB multi-module program shares preparation cleanly!
		{
			const std::string LargeComment = "// " + std::string(3u * 1024u * 1024u, 'a') + "\n";
			const std::string Source = LargeComment + "class Big{public:int v();};int Big::v(){return 42;}";
			auto P1 = LoadSimpleProgram(Source, "j11-9mb-a.vs");
			auto P2 = LoadSimpleProgram(Source, "j11-9mb-a.vs");
			if (!Expect(P1 && P2, "J11: load 9 MiB multi-module fixture")) return false;

			// Add two synthetic 3 MiB sibling source modules to reach >9 MiB total.
			const auto AddLargeModule = [](FProgram& P, const std::string& Name)
			{
				FPackageSourceModule Mod;
				Mod.ModulePath = Name;
				Mod.SourceOwnerId = "project";
				Mod.Source = std::string(3u * 1024u * 1024u, ' ');
				P.PackageSourceModules.push_back(Mod);
				FSourceDocument Raw;
				Raw.Id = Name + ":raw";
				Raw.ModuleId = Name;
				Raw.Text = Mod.Source;
				auto Meta = MutableMetadata(P);
				Meta->Documents.push_back(std::move(Raw));
				FPreprocessLineMap LineMap;
				LineMap.PreprocessedSource = Mod.Source;
				P.PreprocessLineMaps.emplace(Name, std::move(LineMap));
			};
			AddLargeModule(*P1, "j11-9mb-b.vs");
			AddLargeModule(*P1, "j11-9mb-c.vs");
			AddLargeModule(*P2, "j11-9mb-b.vs");
			AddLargeModule(*P2, "j11-9mb-c.vs");

			const auto Session = std::make_shared<FPreparedQuerySession>();
			const FPreparedQueryScope Scope(Session);
			const auto R1 = FPreparedQueryScope::TryPrepare(P1, {}, {}, {}, {}, nullptr);
			const auto R2 = FPreparedQueryScope::TryPrepare(P2, {}, {}, {}, {}, nullptr);
			if (!Expect(R1 && R1->Succeeded() && R2 && R2->Succeeded() && R1->Prepared == R2->Prepared,
			        "J11: 9 MiB multi-module legal large key shares preparation"))
			{
				return false;
			}
		}

		// 3. Large number of short paths (many small imports/dependencies exceeding old 4 MiB framing)
		{
			auto Program = LoadSimpleProgram("int main(){return 0;}", "j11-short-paths.vs");
			if (!Expect(Program != nullptr, "J11: load short paths fixture")) return false;
			auto& Imports = Program->PackageSourceModules.front().Imports;
			Imports.reserve(80000);
			for (std::size_t I = 0; I < 80000; ++I)
			{
				FImportDecl Imp;
				Imp.Path = "p/" + std::to_string(I) + ".vs";
				Imp.ResolvedPath = "/r/" + std::to_string(I) + ".vs";
				Imports.push_back(std::move(Imp));
			}
			std::array<std::uint8_t, 32> Digest{};
			EPreparedQuerySkipReason Skip = EPreparedQuerySkipReason::None;
			if (!Expect(FPreparedQuerySession::ComputeExactKeyDigest(*Program, {}, {}, {}, {}, nullptr, Digest, &Skip) &&
			            Skip == EPreparedQuerySkipReason::None,
			        "J11: 80,000 short paths stream directly without hitting concatenation limit"))
			{
				return false;
			}
		}

		// 4. Metadata node boundary: 262,143 / 262,144 / 262,145 with task and without task
		{
			for (const bool bWithTask : {false, true})
			{
				for (const std::size_t NodeCount : {std::size_t{262143}, std::size_t{262144}, std::size_t{262145}})
				{
					auto TaskState = std::make_shared<FMockTaskState>();
					auto Program = bWithTask
						? LoadWithTask("int main(){return 1;}", "j11-meta.vs", TaskState)
						: LoadSimpleProgram("int main(){return 1;}", "j11-meta.vs");
					if (!Expect(Program != nullptr, "J11: load metadata node count fixture")) return false;

					auto Meta = MutableMetadata(*Program);
					Meta->Nodes.clear();
					Meta->Nodes.resize(NodeCount);
					for (std::size_t I = 0; I < NodeCount; ++I)
					{
						auto& Node = Meta->Nodes[I];
						Node.Id = "n";
						Node.Name = "x";
						Node.Range.Position.Begin = {"j11-meta.vs", 1, 1};
						Node.Range.Position.End = {"j11-meta.vs", 1, 2};
						Node.Origin.Range.Position.Begin = {"j11-meta.vs", 1, 1};
						Node.Origin.Range.Position.End = {"j11-meta.vs", 1, 2};
					}

					std::array<std::uint8_t, 32> Digest{};
					EPreparedQuerySkipReason Skip = EPreparedQuerySkipReason::None;
					if (!Expect(FPreparedQuerySession::ComputeExactKeyDigest(*Program, {}, {}, {}, {}, nullptr, Digest, &Skip) &&
					            Skip == EPreparedQuerySkipReason::None,
					        "J11: streaming key handles 262,143..262,145 metadata nodes with and without task"))
					{
						return false;
					}

					// Verify actual EncodeSourceMetadata output budget still rejects 262,145 nodes!
					if (!bWithTask && NodeCount == 262145)
					{
						std::vector<std::uint8_t> Encoded;
						std::string EncodeError;
						if (!Expect(!EncodeSourceMetadata(*Program->SourceMetadata, Encoded, EncodeError),
						        "J11: actual EncodeSourceMetadata output budget still rejects >262,144 nodes"))
						{
							return false;
						}
					}
				}
			}
		}

		// 5. Same active text & same line mapping count, different source file/span/line/column/order -> MUST NOT share!
		{
			auto P1 = LoadSimpleProgram("int f(){return 1;}", "j11-map.vs");
			auto P2 = LoadSimpleProgram("int f(){return 1;}", "j11-map.vs");
			auto P3 = LoadSimpleProgram("int f(){return 1;}", "j11-map.vs");
			if (!Expect(P1 && P2 && P3, "J11: load line mapping fixture")) return false;

			// Same mapping count in PreprocessLineMaps, different line/column!
			if (!P1->PreprocessLineMaps.empty() && !P2->PreprocessLineMaps.empty())
			{
				auto& Map1 = P1->PreprocessLineMaps.begin()->second;
				auto& Map2 = P2->PreprocessLineMaps.begin()->second;
				if (!Map1.OutByteToPhysical.empty() && !Map2.OutByteToPhysical.empty())
				{
					Map2.OutByteToPhysical[0].Line += 10;
				}
			}

			// Same mapping count in SourceMetadata Document::Mappings, different source file / order!
			auto AddMappings = [](FProgram& P, const std::string& FileA, const std::string& FileB)
			{
				FSourceDocument::FMapping M1;
				M1.Begin = 0; M1.End = 5;
				M1.Origin.Range.SourceId = FileA;
				M1.Origin.Range.Position.Begin = {FileA, 1, 1};
				M1.Origin.Range.Position.End = {FileA, 1, 6};
				FSourceDocument::FMapping M2;
				M2.Begin = 5; M2.End = 10;
				M2.Origin.Range.SourceId = FileB;
				M2.Origin.Range.Position.Begin = {FileB, 2, 1};
				M2.Origin.Range.Position.End = {FileB, 2, 6};
				auto Meta = MutableMetadata(P);
				Meta->Documents.front().Mappings = {M1, M2};
			};
			AddMappings(*P1, "src-a.vs", "src-b.vs");
			AddMappings(*P3, "src-b.vs", "src-a.vs"); // swapped order, same count!

			std::array<std::uint8_t, 32> D1{}, D2{}, D3{};
			if (!Expect(FPreparedQuerySession::ComputeExactKeyDigest(*P1, {}, {}, {}, {}, nullptr, D1) &&
			            FPreparedQuerySession::ComputeExactKeyDigest(*P2, {}, {}, {}, {}, nullptr, D2) &&
			            FPreparedQuerySession::ComputeExactKeyDigest(*P3, {}, {}, {}, {}, nullptr, D3) &&
			            D1 != D2 && D1 != D3 && D2 != D3,
			        "J11: identical active text and mapping count with different positions/order produce distinct keys"))
			{
				return false;
			}
		}

		// 6. Cooperative cancellation during streaming key hash
		{
			auto Program = LoadSimpleProgram("int f(){return 1;}", "j11-cancel.vs");
			auto Meta = MutableMetadata(*Program);
			for (auto& Doc : Meta->Documents)
			{
				if (Doc.Id == "j11-cancel.vs:raw")
				{
					Doc.Text.append(256u * 1024u, ' ');
				}
			}
			std::atomic<int> Checks{0};
			const FAnalysisControlScope Control([&]() { return Checks.fetch_add(1) >= 2; });
			bool bCancelled = false;
			try
			{
				std::array<std::uint8_t, 32> Digest{};
				(void)FPreparedQuerySession::ComputeExactKeyDigest(*Program, {}, {}, {}, {}, nullptr, Digest);
			}
			catch (const FAnalysisCancelled&)
			{
				bCancelled = true;
			}
			if (!Expect(bCancelled, "J11: streaming SHA-256 responds to cancellation during 64 KiB chunking"))
			{
				return false;
			}
		}

		return true;
	}

	// =========================================================================
	// J12: Dual-path coalescing (background + caller), cancellation, re-entrancy,
	//      single task close, close failure, public cancellable Workspace APIs
	// =========================================================================
	bool TestJ12CoalescingCancellationAndTaskClose()
	{
		// 1. Caller-thread coalescing with sync barrier: two threads overlap -> only 1 Prepare,
		//    each task closed exactly once on its owning thread!
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			auto State1 = std::make_shared<FMockTaskState>();
			auto State2 = std::make_shared<FMockTaskState>();
			std::atomic<int> CallerPrepares{0}, CallerJoins{0}, ValidatedReuses{0};
			std::promise<void> LeaderRegistered, AllowLeaderContinue;
			auto LeaderReady = LeaderRegistered.get_future();
			auto ContinueFuture = AllowLeaderContinue.get_future().share();

			auto T1 = std::async(std::launch::async, [&]()
			{
				auto P1 = LoadWithTask("class C{public:int f();};int C::f(){return 9;}", "j12-caller.vs", State1);
				const FPreparedQueryScope Scope(Session);
				const FAnalysisControlScope Control({}, [&](std::string_view Stage, double)
				{
					if (Stage == "prepare.query.caller.started")
					{
						LeaderRegistered.set_value();
						(void)ContinueFuture.wait_for(std::chrono::seconds(5));
					}
					else if (Stage == "prepare.query.caller")
					{
						CallerPrepares.fetch_add(1);
					}
				});
				return FPreparedQueryScope::TryPrepare(P1, {}, {}, {}, {}, nullptr);
			});

			if (!Expect(LeaderReady.wait_for(std::chrono::seconds(5)) == std::future_status::ready,
			        "J12: caller leader registered in-flight job"))
			{
				AllowLeaderContinue.set_value();
				(void)T1.get();
				return false;
			}

			std::promise<void> WaiterJoining;
			auto WaiterReady = WaiterJoining.get_future();
			auto T2 = std::async(std::launch::async, [&]()
			{
				auto P2 = LoadWithTask("class C{public:int f();};int C::f(){return 9;}", "j12-caller.vs", State2);
				const FPreparedQueryScope Scope(Session);
				const FAnalysisControlScope Control({}, [&](std::string_view Stage, double)
				{
					if (Stage == "prepare.query.caller.joined")
					{
						CallerJoins.fetch_add(1);
					}
					else if (Stage == "prepare.query.reused-validated")
					{
						ValidatedReuses.fetch_add(1);
					}
				});
				WaiterJoining.set_value();
				return FPreparedQueryScope::TryPrepare(P2, {}, {}, {}, {}, nullptr);
			});

			(void)WaiterReady.wait_for(std::chrono::seconds(5));
			std::this_thread::sleep_for(std::chrono::milliseconds(30));
			AllowLeaderContinue.set_value();

			const auto R1 = T1.get();
			const auto R2 = T2.get();
			if (!Expect(R1 && R1->Succeeded() && R2 && R2->Succeeded() && R1->Prepared == R2->Prepared &&
			            CallerPrepares.load() == 1 && CallerJoins.load() == 1 && ValidatedReuses.load() == 1 &&
			            State1->CloseCount.load() == 1 && State2->CloseCount.load() == 1 &&
			            !State1->bClosedOnWrongThread.load() && !State2->bClosedOnWrongThread.load() &&
			            State2->MatchCount.load() == 1,
			        "J12: caller-thread overlapping requests coalesce to 1 prepare and close each task once on its own thread"))
			{
				return false;
			}
		}

		// 2. Caller-thread leader cancels -> un-cancelled waiter wakes, self-prepares, succeeds; both tasks closed once!
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			auto State1 = std::make_shared<FMockTaskState>();
			auto State2 = std::make_shared<FMockTaskState>();
			std::atomic<bool> CancelLeader{false};
			std::promise<void> LeaderRegistered, AllowLeaderCancel;
			auto LeaderReady = LeaderRegistered.get_future();
			auto CancelFuture = AllowLeaderCancel.get_future().share();

			auto T1 = std::async(std::launch::async, [&]()
			{
				auto P1 = LoadWithTask("class C{public:int f();};int C::f(){return 11;}", "j12-lead-cancel.vs", State1);
				const FPreparedQueryScope Scope(Session);
				const FAnalysisControlScope Control([&]() { return CancelLeader.load(); },
				    [&](std::string_view Stage, double)
				    {
					    if (Stage == "prepare.query.caller.started")
					    {
						    LeaderRegistered.set_value();
						    (void)CancelFuture.wait_for(std::chrono::seconds(5));
					    }
				    });
				try
				{
					(void)FPreparedQueryScope::TryPrepare(P1, {}, {}, {}, {}, nullptr);
					return false;
				}
				catch (const FAnalysisCancelled&)
				{
					return true;
				}
			});

			if (!Expect(LeaderReady.wait_for(std::chrono::seconds(5)) == std::future_status::ready,
			        "J12: leader registers before cancellation test"))
			{
				AllowLeaderCancel.set_value();
				(void)T1.get();
				return false;
			}

			auto T2 = std::async(std::launch::async, [&]()
			{
				auto P2 = LoadWithTask("class C{public:int f();};int C::f(){return 11;}", "j12-lead-cancel.vs", State2);
				const FPreparedQueryScope Scope(Session);
				return FPreparedQueryScope::TryPrepare(P2, {}, {}, {}, {}, nullptr);
			});

			std::this_thread::sleep_for(std::chrono::milliseconds(30));
			CancelLeader.store(true);
			AllowLeaderCancel.set_value();

			const bool bLeaderCancelled = T1.get();
			const auto R2 = T2.get();
			if (!Expect(bLeaderCancelled && R2 && R2->Succeeded() &&
			            State1->CloseCount.load() == 1 && State2->CloseCount.load() == 1 &&
			            !State1->bClosedOnWrongThread.load() && !State2->bClosedOnWrongThread.load(),
			        "J12: leader cancellation lets waiter re-compete/self-prepare and closes both tasks once"))
			{
				return false;
			}
		}

		// 3. Caller-thread waiter cancels independently -> leader succeeds; both tasks closed once!
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			auto State1 = std::make_shared<FMockTaskState>();
			auto State2 = std::make_shared<FMockTaskState>();
			std::atomic<bool> CancelWaiter{false};
			std::promise<void> LeaderRegistered, ReleaseLeader;
			auto LeaderReady = LeaderRegistered.get_future();
			auto ReleaseFuture = ReleaseLeader.get_future().share();

			auto T1 = std::async(std::launch::async, [&]()
			{
				auto P1 = LoadWithTask("class C{public:int f();};int C::f(){return 12;}", "j12-wait-cancel.vs", State1);
				const FPreparedQueryScope Scope(Session);
				const FAnalysisControlScope Control({}, [&](std::string_view Stage, double)
				{
					if (Stage == "prepare.query.caller.started")
					{
						LeaderRegistered.set_value();
						(void)ReleaseFuture.wait_for(std::chrono::seconds(5));
					}
				});
				return FPreparedQueryScope::TryPrepare(P1, {}, {}, {}, {}, nullptr);
			});

			(void)LeaderReady.wait_for(std::chrono::seconds(5));
			auto T2 = std::async(std::launch::async, [&]()
			{
				auto P2 = LoadWithTask("class C{public:int f();};int C::f(){return 12;}", "j12-wait-cancel.vs", State2);
				const FPreparedQueryScope Scope(Session);
				const FAnalysisControlScope Control([&]() { return CancelWaiter.load(); });
				try
				{
					(void)FPreparedQueryScope::TryPrepare(P2, {}, {}, {}, {}, nullptr);
					return false;
				}
				catch (const FAnalysisCancelled&)
				{
					return true;
				}
			});

			std::this_thread::sleep_for(std::chrono::milliseconds(30));
			CancelWaiter.store(true);
			const bool bWaiterCancelled = T2.get();
			ReleaseLeader.set_value();
			const auto R1 = T1.get();
			if (!Expect(bWaiterCancelled && R1 && R1->Succeeded() &&
			            State1->CloseCount.load() == 1 && State2->CloseCount.load() == 1 &&
			            !State1->bClosedOnWrongThread.load() && !State2->bClosedOnWrongThread.load(),
			        "J12: waiter cancels independently while leader completes; both tasks closed once"))
			{
				return false;
			}
		}

		// 4. Close failure on hit MUST NOT publish success; task still closed once!
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			auto State1 = std::make_shared<FMockTaskState>();
			auto State2 = std::make_shared<FMockTaskState>();
			State2->bCloseSucceeds = false;

			auto P1 = LoadWithTask("int main(){return 5;}", "j12-close-fail.vs", State1);
			auto P2 = LoadWithTask("int main(){return 5;}", "j12-close-fail.vs", State2);
			const FPreparedQueryScope Scope(Session);
			const auto R1 = FPreparedQueryScope::TryPrepare(P1, {}, {}, {}, {}, nullptr);
			const auto R2 = FPreparedQueryScope::TryPrepare(P2, {}, {}, {}, {}, nullptr);
			if (!Expect(R1 && R1->Succeeded() && R2 && !R2->Succeeded() && !R2->Diagnostics.empty() &&
			            State1->CloseCount.load() == 1 && State2->CloseCount.load() == 1,
			        "J12: task close failure on cache hit does not publish success and preserves close diagnostics"))
			{
				return false;
			}
		}

		// 5. Pre-check rejection (non-cacheable task) does NOT close task prematurely; fallback Prepare closes it once!
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			auto State = std::make_shared<FMockTaskState>();
			auto P = LoadWithTask("int main(){return 6;}", "j12-noncache.vs", State, false);
			const FPreparedQueryScope Scope(Session);
			const auto Shared = FPreparedQueryScope::TryPrepare(P, {}, {}, {}, {}, nullptr);
			if (!Expect(!Shared && P != nullptr && State->CloseCount.load() == 0,
			        "J12: pre-check rejection leaves task unclosed and Program intact for fallback"))
			{
				return false;
			}
			const auto Fallback = VeroScriptProgramPreparation::Prepare(std::move(P), {}, nullptr, nullptr);
			if (!Expect(Fallback.Succeeded() && State->CloseCount.load() == 1,
			        "J12: fallback Prepare closes non-taken task exactly once"))
			{
				return false;
			}
		}

		// 6. Re-entrancy on same thread (nested TryPrepare for same key on leader thread) does NOT deadlock!
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			auto OuterState = std::make_shared<FMockTaskState>();
			auto InnerState = std::make_shared<FMockTaskState>();
			bool bInnerSucceeded = false;
			const FPreparedQueryScope Scope(Session);
			const FAnalysisControlScope Control({}, [&](std::string_view Stage, double)
			{
				if (Stage == "prepare.query.caller.started")
				{
					auto InnerProg = LoadWithTask("int main(){return 7;}", "j12-reenter.vs", InnerState);
					const auto InnerRes = FPreparedQueryScope::TryPrepare(InnerProg, {}, {}, {}, {}, nullptr);
					bInnerSucceeded = InnerRes && InnerRes->Succeeded();
				}
			});
			auto OuterProg = LoadWithTask("int main(){return 7;}", "j12-reenter.vs", OuterState);
			const auto OuterRes = FPreparedQueryScope::TryPrepare(OuterProg, {}, {}, {}, {}, nullptr);
			const auto Stats = Session->GetStats();
			if (!Expect(OuterRes && OuterRes->Succeeded() && bInnerSucceeded &&
			            OuterState->CloseCount.load() == 1 && InnerState->CloseCount.load() == 1 &&
			            Stats.SkipCount(EPreparedQuerySkipReason::ReentrantCaller) >= 1,
			        "J12: same-thread re-entrant TryPrepare avoids deadlock, records ReentrantCaller, closes each task once"))
			{
				return false;
			}
		}

		// 7. Public cancellable Workspace APIs: AnalyzeDocument, both AnalyzeAll, OutlineDocument
		{
			VeroScriptWorkspace Workspace;
			Workspace.OpenDocument("j12-a.vs", "int a(){return 1;}");
			Workspace.OpenDocument("j12-b.vs", "int b(){return 2;}");
			Workspace.OpenDocument("j12-c.vs", "int c(){return 3;}");

			FWorkspaceQueryControl AlwaysCancel;
			AlwaysCancel.ShouldCancel = []() { return true; };

			const auto CancelledDoc = Workspace.AnalyzeDocument("j12-a.vs", AlwaysCancel);
			const auto CancelledAll = Workspace.AnalyzeAll(AlwaysCancel);
			const auto CancelledOutline = Workspace.OutlineDocument("j12-a.vs", AlwaysCancel);
			if (!Expect(CancelledDoc.bCancelled && !CancelledDoc.Result.bSuccess && CancelledDoc.Result.Diagnostics.empty() &&
			            CancelledAll.bCancelled && !CancelledAll.Result.bSuccess && CancelledAll.Result.Diagnostics.empty() &&
			            CancelledOutline.bCancelled && !CancelledOutline.Result.bSuccess && CancelledOutline.Result.Symbols.empty(),
			        "J12: cancellable AnalyzeDocument/AnalyzeAll/OutlineDocument return bCancelled without escaping exception"))
			{
				return false;
			}

			// Multi-document AnalyzeAll(OnDocument, Control): cancel after first callback -> stop remaining!
			std::atomic<bool> bStopAfterFirst{false};
			std::size_t CallbackCount = 0;
			FWorkspaceQueryControl CancelAfterFirst;
			CancelAfterFirst.ShouldCancel = [&]() { return bStopAfterFirst.load(); };
			const auto PartialBatch = Workspace.AnalyzeAll(
				[&](std::string_view, const FAnalyzeResult&)
				{
					++CallbackCount;
					bStopAfterFirst.store(true);
				},
				CancelAfterFirst);
			if (!Expect(PartialBatch.bCancelled && !PartialBatch.Result.bSuccess && CallbackCount == 1,
			        "J12: AnalyzeAll(OnDocument) stops subsequent callbacks after cancel and does not report success"))
			{
				return false;
			}

			// Next un-cancelled request succeeds cleanly!
			const auto NextDoc = Workspace.AnalyzeDocument("j12-a.vs", {});
			const auto NextOutline = Workspace.OutlineDocument("j12-a.vs", {});
			const auto NextAll = Workspace.AnalyzeAll(FWorkspaceQueryControl{});
			if (!Expect(!NextDoc.bCancelled && NextDoc.Result.bSuccess &&
			            !NextOutline.bCancelled && NextOutline.Result.bSuccess && !NextOutline.Result.Symbols.empty() &&
			            !NextAll.bCancelled && NextAll.Result.bSuccess,
			        "J12: subsequent un-cancelled requests succeed cleanly"))
			{
				return false;
			}
		}

		// 8. Concurrent exact same-version semantic tokens, outline, and diagnostics on Workspace
		{
			VeroScriptWorkspace Workspace;
			Workspace.OpenDocument("j12-concurrent.vs",
				"class Alpha{public:int run();};int Alpha::run(){return 10;}void main(){Alpha a=Alpha();print(a.run());}");
			auto FSem = std::async(std::launch::async, [&]() { return Workspace.SemanticTokensDocument("j12-concurrent.vs"); });
			auto FOut = std::async(std::launch::async, [&]() { return Workspace.OutlineDocument("j12-concurrent.vs", {}); });
			auto FDiag = std::async(std::launch::async, [&]() { return Workspace.AnalyzeDocument("j12-concurrent.vs", {}); });
			const auto Sem = FSem.get();
			const auto Out = FOut.get();
			const auto Diag = FDiag.get();
			if (!Expect(Sem.bSuccess && !Sem.bCancelled && !Sem.Tokens.empty() &&
			            !Out.bCancelled && Out.Result.bSuccess && !Out.Result.Symbols.empty() &&
			            !Diag.bCancelled && Diag.Result.bSuccess,
			        "J12: concurrent same-version semantic tokens, outline, and diagnostics all succeed"))
			{
				return false;
			}
		}

		return true;
	}

	// =========================================================================
	// J13: Skip reasons & terminal stats at 0 ms, cross-edit candidate container,
	//      eviction, close/project-switch revocation, reverse references
	// =========================================================================
	bool TestJ13SkipTelemetryAndCandidateContainer()
	{
		// 1. Trigger and observe distinct skip reasons + 1 terminal outcome per attempt at 0 ms
		{
			const auto Session = std::make_shared<FPreparedQuerySession>();
			std::vector<std::string> SkipStages;
			const FPreparedQueryScope Scope(Session, EWorkspaceQueryKind::Diagnostics);
			const FAnalysisControlScope Control({}, [&](std::string_view Stage, double)
			{
				if (Stage.rfind("prepare.query.skip.", 0) == 0)
				{
					SkipStages.emplace_back(Stage);
				}
			});

			// 1a. Non-exact source (NotEnteredNonExactSource -> FallbackFullPrepare)
			{
				auto P = LoadSimpleProgram("class A{public:int f();};int A::f(){return 1;}", "j13-nonexact.vs");
				FOutlineOptions Opts;
				if (!Expect(PrepareQueryProgram(P, Opts, nullptr, nullptr, nullptr, nullptr, false),
				        "J13: non-exact source prepare succeeds via fallback"))
				{
					return false;
				}
			}

			// 1b. File compile (NotEnteredFileCompile -> FallbackFullPrepare)
			{
				const auto TempDir = std::filesystem::temp_directory_path() /
					("vero-up06-j13-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
				std::filesystem::create_directories(TempDir);
				const auto FilePath = TempDir / "file.vs";
				{
					std::ofstream Out(FilePath, std::ios::binary);
					Out << "int main(){return 1;}\n";
				}
				const auto Compiled = CompileToolingFile(PathUtil::ToUtf8(FilePath), {});
				std::error_code Ec;
				std::filesystem::remove_all(TempDir, Ec);
				if (!Expect(Compiled.bSuccess, "J13: file compile succeeds via fallback"))
				{
					return false;
				}
			}

			// 1c. Processor read observation active with registry -> NotEnteredProcessorReadObservation
			{
				auto Reg = std::make_shared<FCompileProcessorRegistry>();
				Reg->Freeze();
				FCompileOptions Opts;
				Opts.CompileProcessing.Registry = Reg;
				FToolingCompileFileObservation::FStamps Stamps;
				bool bChanged = false;
				FToolingCompileFileObservation Observe(Stamps, bChanged, nullptr);
				const auto Compiled = CompileToolingSource("int main(){return 1;}", "j13-obs.vs", Opts);
				if (!Expect(Compiled.bSuccess, "J13: observed compile with registry succeeds via fallback"))
				{
					return false;
				}
			}

			// 1d. Unstable external host bindings (not runtime snapshot) -> key rejected
			{
				FHostBindingRegistry UnstableCatalog;
				auto P = LoadSimpleProgram("int main(){return 1;}", "j13-unstable-host.vs");
				const auto Shared = FPreparedQueryScope::TryPrepare(P, {}, {}, {}, {}, &UnstableCatalog);
				if (!Expect(!Shared, "J13: unstable external host binding catalog rejected at key generation"))
				{
					return false;
				}
			}

			// 1e. DeltaRejected observable
			FPreparedQueryScope::RecordDeltaRejected();

			const auto Stats = Session->GetStats();
			if (!Expect(Stats.SkipCount(EPreparedQuerySkipReason::NotEnteredNonExactSource) == 1 &&
			            Stats.SkipCount(EPreparedQuerySkipReason::NotEnteredFileCompile) == 1 &&
			            Stats.SkipCount(EPreparedQuerySkipReason::NotEnteredProcessorReadObservation) == 1 &&
			            Stats.SkipCount(EPreparedQuerySkipReason::UnstableExternalHostBindings) == 1 &&
			            Stats.SkipCount(EPreparedQuerySkipReason::DeltaRejected) == 1 &&
			            Stats.TerminalCount(EPreparedQueryTerminalOutcome::FallbackFullPrepare) == 3 &&
			            !SkipStages.empty(),
			        "J13: all skip reasons and terminal counts are individually observable at 0 ms"))
			{
				return false;
			}
		}

		// 2. Cross-edit immutable candidate container: survive edit, separate from exact hit,
		//    evict on capacity, revoke on CloseDocument / host release!
		{
			const auto SessionV1 = std::make_shared<FPreparedQuerySession>();
			SessionV1->SetCandidateLimits(2, 64u * 1024u * 1024u);

			auto P1 = LoadSimpleProgram("class A{public:int f();};int A::f(){return 1;}", "j13-cand-a.vs");
			{
				const FPreparedQueryScope Scope(SessionV1);
				const auto R1 = FPreparedQueryScope::TryPrepare(P1, {}, {}, {}, {}, nullptr);
				if (!Expect(R1 && R1->Succeeded() && SessionV1->CandidateCount() == 1,
				        "J13: validated preparation stores immutable candidate snapshot"))
				{
					return false;
				}
			}

			// Simulate edit: create next version and retire V1.
			const auto SessionV2 = FPreparedQuerySession::CreateNextVersion(*SessionV1);
			SessionV1->Retire();

			auto P1Edited = LoadSimpleProgram("class A{public:int f();};int A::f(){return 2;}", "j13-cand-a.vs");
			const auto PrevCandidate = SessionV2->FindPreviousCandidate(*P1Edited, {}, {}, {}, {}, nullptr);
			if (!Expect(PrevCandidate != nullptr && PrevCandidate->Prepared != nullptr &&
			            PrevCandidate->WorkspaceVersion == 1 && PrevCandidate->bDiagnosticFree,
			        "J13: next workspace version locates previous immutable candidate by family key"))
			{
				return false;
			}

			// Store 2 more distinct entries to trigger capacity eviction (limit = 2).
			auto PB = LoadSimpleProgram("class B{public:int f();};int B::f(){return 1;}", "j13-cand-b.vs");
			auto PC = LoadSimpleProgram("class C{public:int f();};int C::f(){return 1;}", "j13-cand-c.vs");
			{
				const FPreparedQueryScope Scope(SessionV2);
				(void)FPreparedQueryScope::TryPrepare(PB, {}, {}, {}, {}, nullptr);
				(void)FPreparedQueryScope::TryPrepare(PC, {}, {}, {}, {}, nullptr);
			}
			const auto StatsAfterEvict = SessionV2->GetStats();
			if (!Expect(SessionV2->CandidateCount() == 2 && StatsAfterEvict.CandidateEvictedCount >= 1,
			        "J13: bounded candidate container evicts oldest entries when over capacity"))
			{
				return false;
			}

			// Revoke by path and revoke all
			SessionV2->RevokeCandidatesForPath("j13-cand-b.vs");
			if (!Expect(SessionV2->CandidateCount() == 1, "J13: RevokeCandidatesForPath removes matching candidate"))
			{
				return false;
			}
			SessionV2->RevokeAllCandidates();
			if (!Expect(SessionV2->CandidateCount() == 0 && SessionV2->GetStats().CandidateRevokedCount >= 2,
			        "J13: RevokeAllCandidates clears remaining candidates and tracks revocations"))
			{
				return false;
			}
		}

		// 3. Continuous edits, closing an import + external disk edit, swapping same-name dependency,
		//    and reverse reference queries return ONLY the current version!
		{
			const auto TempDir = std::filesystem::temp_directory_path() /
				("vero-up06-j13-ws-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
			std::filesystem::create_directories(TempDir);
			const std::string DepPath = PathUtil::ToUtf8(TempDir / "dep.vs");
			const std::string MainPath = PathUtil::ToUtf8(TempDir / "main.vs");
			{
				std::ofstream Out(DepPath, std::ios::binary);
				Out << "export int helper(){return 1;}\n";
			}

			VeroScriptWorkspace Workspace;
			FWorkspaceOptions Opts;
			Opts.ImportPaths.push_back(PathUtil::ToUtf8(TempDir));
			Workspace.SetOptions(Opts);
			Workspace.OpenDocument(DepPath, "export int helper(){return 100;}");
			Workspace.OpenDocument(MainPath, "import \"dep.vs\";\nint main(){return helper();}\n");

			const auto OpenAnalyze = Workspace.AnalyzeDocument(MainPath, {});
			if (!Expect(!OpenAnalyze.bCancelled && OpenAnalyze.Result.bSuccess,
			        "J13: workspace analyzes with open overlay import"))
			{
				std::error_code Ec;
				std::filesystem::remove_all(TempDir, Ec);
				return false;
			}

			// Close dep overlay, then modify dep.vs on disk to break symbol name -> must reflect disk!
			Workspace.CloseDocument(DepPath);
			{
				std::ofstream Out(DepPath, std::ios::binary);
				Out << "export int renamed_helper(){return 2;}\n";
			}
			const auto AfterDiskChange = Workspace.AnalyzeDocument(MainPath, {});
			if (!Expect(!AfterDiskChange.bCancelled && !AfterDiskChange.Result.bSuccess,
			        "J13: closing import and editing on disk invalidates old overlay and reflects current disk"))
			{
				std::error_code Ec;
				std::filesystem::remove_all(TempDir, Ec);
				return false;
			}

			// Restore helper() on disk, edit main.vs continuously, check reverse references on helper()!
			{
				std::ofstream Out(DepPath, std::ios::binary);
				Out << "export int helper(){return 3;}\n";
			}
			Workspace.UpdateDocument(MainPath, "import \"dep.vs\";\n\nint main(){return helper();}\n");
			const auto Restored = Workspace.AnalyzeDocument(MainPath, {});
			const auto Refs = Workspace.FindReferencesDocument(MainPath, {3, 20});
			const bool bHasCurrentLineRef = std::any_of(Refs.References.begin(), Refs.References.end(),
				[&](const FReferenceHit& Hit)
				{
					return PathUtil::Equal(Hit.FileLabel, MainPath) && Hit.Range.StartLine == 3;
				});
			const bool bHasStaleLineRef = std::any_of(Refs.References.begin(), Refs.References.end(),
				[&](const FReferenceHit& Hit)
				{
					return PathUtil::Equal(Hit.FileLabel, MainPath) && Hit.Range.StartLine == 2;
				});
			std::error_code Ec;
			std::filesystem::remove_all(TempDir, Ec);
			if (!Expect(!Restored.bCancelled && Restored.Result.bSuccess &&
			            Refs.bSuccess && bHasCurrentLineRef && !bHasStaleLineRef,
			        "J13: reverse reference query after edits returns only current-version ranges"))
			{
				return false;
			}

			const auto WsStats = Workspace.GetPreparedQueryStats();
			if (!Expect(WsStats.QueryKindStats[static_cast<std::size_t>(EWorkspaceQueryKind::Diagnostics)].QueryCount >= 3 &&
			            WsStats.QueryKindStats[static_cast<std::size_t>(EWorkspaceQueryKind::References)].QueryCount >= 1 &&
			            WsStats.TotalTerminalCount() >= 3,
			        "J13: workspace stats record per-query-kind counts and terminal outcomes"))
			{
				return false;
			}
		}

		return true;
	}
}

int main()
{
	if (!TestJ11StreamingKey())
	{
		return EXIT_FAILURE;
	}
	if (!TestJ12CoalescingCancellationAndTaskClose())
	{
		return EXIT_FAILURE;
	}
	if (!TestJ13SkipTelemetryAndCandidateContainer())
	{
		return EXIT_FAILURE;
	}
	std::cout << "VeroScriptPreparedQueryUp06Tests: PASS\n";
	return EXIT_SUCCESS;
}
