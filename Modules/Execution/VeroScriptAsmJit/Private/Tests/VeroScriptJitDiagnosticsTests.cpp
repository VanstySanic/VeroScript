// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptVmBackendLoader.h"
#include "VeroScriptVm.h"
#include "VeroScriptModuleMeta.h"
#include "../../../../../VeroScript/Private/Tests/VeroScriptTestJitCapabilities.h"
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
using namespace VeroScript;
namespace
{
	void Require(bool Ok, const std::string &Message)
	{
		if (!Ok)
		{
			throw std::runtime_error(Message);
		}
	}
	std::uint16_t Index(const FBytecodeModule& Module, std::string_view Name, std::uint8_t Arity = 0)
	{
		std::uint16_t Result = 0;
		if (ModuleMeta::TryResolveFreeFunction(Module, Name, Arity, Result) == EMethodResolveStatus::Found) return Result;
		throw std::runtime_error("missing function " + std::string(Name));
	}
}
int main(int Argc, char** Argv)
{
	try
	{
		Require(Argc == 4, "expected VM, JIT and stdlib paths");
		std::string Error;
		auto VmFactory = LoadVmBackend(Argv[1], Error); Require(!!VmFactory, Error);
		auto JitFactory = LoadJitBackend(Argv[2], Error); Require(!!JitFactory, Error);
		const bool NativeCode = JitFactory->GetDescription().bNativeCode;
		FCompileOptions Options; Options.ScriptCompileExtensions.VmBackendFactory = VmFactory;
		Options.StdlibSearchPaths = {Argv[3]};
		auto Compiled = VeroScriptCompile::CompileSource(R"VS(
int answer(){return 7;}
int Sum(int n){int result=0;for(int i=0;i<n;i++)result+=i;return result;}
int TraceInner(int n){return Sum(n)+1;}
int TraceCalls(int n){return TraceInner(n)+TraceInner(n+1);}
int64 Widened(int step){int64 total=3000000000i64;for(int i=0;i<300;i++)total+=step;return total;}
uint64 WidenedUnsigned(unsigned int step)
{
	uint64 total = 9223372036854775808u64;
	for (int i = 0; i < 300; i++) total += step;
	return total;
}
int64 Overflow(int step){int64 total=9223372036854775807i64;total+=step;return total;}
void MixedRegion(int n){int total=0;for(int i=0;i<n;i++)total+=i%7;print("done {}",total);}
void IndependentPush(array<int> first, array<int> second, int n)
{
	for(int i=0;i<n;i++) first.push(i);
	for(int i=0;i<n;i++) second.push(i+1);
}
class Cell{public:int value;}
void SetFields(){Cell cell=Cell();cell.value=3;cell.value=4;cell.value=5;}
int MapRegion(int count)
{
	map<int,int> values=map<int,int>();
	int total=0;
	for(int i=0;i<count;i++)
	{
		values[i]=i;
		total+=values[i];
	}
	assert(total==count*(count-1)/2);
	return total;
}
int Reference(ref int value){return value;}
int ReadOnlyLoop(const ref int value, int count)
{
	int result = 0;
	for (int i = 0; i < count; i++) result += value;
	return result;
}
int CallReadOnlyLoop(int value){return ReadOnlyLoop(ref value, 128);}
int CallCapturedLoop(int value)
{
	auto run = [&value]()->int { return ReadOnlyLoop(ref value, 128); };
	return run();
}
int CallLocalCapture(int value)
{
	auto increment = [&value]()->int { ++value; return value; };
	return increment() + value;
}
int CallAliasedCapture(int value)
{
	auto observe = [&value](int original)->int { ++value; return original; };
	return observe(value) * 10 + value;
}
int CallReadOnlyCapture(int value)
{
	const int copy = value;
	auto read = [&copy]()->int { return copy; };
	return read();
}
int Protected(){try{return 7;}finally{int value=1;}}
void main(){print(answer());}
)VS", "jit-diagnostics.vs", Options);
		Require(!!Compiled.Module, Compiled.Error.Message);
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		Require(Vm.SetVmBackendFactory(VmFactory, Error), Error);
		Require(Vm.SetJitBackendFactory(JitFactory, Error), Error);
		Vm.SetExecutionBackend(EExecutionBackend::Jit);
		FJitPolicy Policy; Policy.Diagnostics = {32, 32, true, 32}; Vm.SetJitPolicy(Policy);
		FValue Result;
		Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "answer"), {}, nullptr, &Result), Vm.GetError().Message);
		Require(std::get<std::int32_t>(Result) == 7, "native result");
		const auto Stats = Vm.GetJitStats();
		Require(NativeCode ? Stats.NativeLeafExecutions + Stats.NativeCfgExecutions == 1
			: Stats.NativeLeafExecutions + Stats.NativeCfgExecutions == 0, "actual ordinary native entry count matches backend capability");
		Require(Stats.ScalarNativeFastPathCalls == 0, "script native entry is not a host scalar-native call");
		const auto Diagnostics = Vm.GetJitDiagnostics();
		Require(Diagnostics.Functions.size() == 1 && Diagnostics.Functions[0].Calls == 1 && Diagnostics.Functions[0].Returned == 1,
			"one logical entry without double-counting its runtime frame");
		Require(Diagnostics.Functions[0].InclusiveNanoseconds >= Diagnostics.Functions[0].SelfNanoseconds, "inclusive/self time");
		Require(Diagnostics.Functions[0].PlannedKind != EJitExecutionKind::Unknown, "successful plans are queryable without a fallback event");
		if (NativeCode)
		{
			Require(Diagnostics.Functions[0].PlanReason.empty(), "native snapshot has no obsolete fallback text");
		}
		Vm.ResetJitStats();
		Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "Sum", 1), {std::int32_t{16}}, nullptr, &Result), Vm.GetError().Message);
		Require(std::get<std::int32_t>(Result) == 120, "CFG result");
		Require(Vm.GetJitStats().NativeCfgExecutions ==
		    (Test::SupportsAsmJitControlFlow(JitFactory->GetDescription()) ? 1u : 0u),
		    "actual CFG entry count matches backend capability");
		const bool NativeX64 = NativeCode && std::string_view(GetHostPlatformInfo().Architecture) == "x64";
		if (Test::SupportsAsmJitControlFlow(JitFactory->GetDescription()))
		{
			const auto Caller = Index(*Compiled.Module, "TraceCalls", 1);
			const auto& Code = Compiled.Module->Functions[Caller].Code;
			std::vector<std::size_t> CallOffsets;
			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				const auto Op = static_cast<EOpcode>(Code[Ip]);
				if (Op == EOpcode::Call)
				{
					CallOffsets.push_back(Ip);
				}
				Ip += Bytecode::InstructionSize(Op);
			}
			Require(CallOffsets.size() == 2, "trace fixture has two call offsets");
			Vm.ResetJitStats();
			Require(Vm.ExecuteFunction(*Compiled.Module, Caller, {std::int32_t{5}}, nullptr, &Result)
			    && std::get<std::int32_t>(Result) == 27, "two native call sites return the expected result");
			const auto Trace = Vm.GetJitDiagnostics();
			for (const auto Offset : CallOffsets)
			{
				Require(std::any_of(Trace.Sites.begin(), Trace.Sites.end(), [&](const auto& Site)
				{
					return Site.FunctionIndex == Caller && Site.Kind == EJitSiteKind::DirectCall &&
					    Site.BytecodeOffset == Offset &&
					    Site.Outcomes[static_cast<std::size_t>(EJitSiteOutcome::Native)] == 1;
				}), "each helper-mediated native call reports its own bytecode offset");
			}
		}
		const auto ReadOnly = Index(*Compiled.Module, "CallReadOnlyLoop", 1);
		const auto CapturedLoop = Index(*Compiled.Module, "CallCapturedLoop", 1);
		const auto ReadOnlyTarget = Index(*Compiled.Module, "ReadOnlyLoop", 2);
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			Vm.SetExecutionBackend(Mode);
			for (const auto Entry : {ReadOnly, CapturedLoop})
			{
				Require(Vm.ExecuteFunction(*Compiled.Module, Entry, {std::int32_t{-3}}, nullptr, &Result) &&
				    std::get<std::int32_t>(Result) == -384, "read-only scalar references preserve signed values");
				if (Mode == EExecutionBackend::Jit && Test::SupportsAsmJitControlFlow(JitFactory->GetDescription()))
				{
					const auto Snapshot = Vm.GetJitDiagnostics();
					const auto Item = std::find_if(Snapshot.Functions.begin(), Snapshot.Functions.end(),
					    [ReadOnlyTarget](const auto& Function) { return Function.FunctionIndex == ReadOnlyTarget; });
					Require(Item != Snapshot.Functions.end() &&
					    Item->Executions[static_cast<std::size_t>(EJitExecutionKind::NativeCfg)] == 1,
					    "eligible read-only reference loop executes native code");
				}
			}
			Require(!Vm.ExecuteFunction(*Compiled.Module, ReadOnly,
			    {std::numeric_limits<std::int32_t>::max()}, nullptr, &Result) &&
			    Vm.GetError().MessageId == "diag.integer_overflow",
			    "scalar reference addition reports signed overflow on every backend");
		}
		Vm.SetExecutionLimits({32, 0});
		Require(!Vm.ExecuteFunction(*Compiled.Module, ReadOnly, {std::int32_t{-3}}, nullptr, &Result) &&
		    Vm.GetError().MessageId == "diag.runtime_execution_instruction_limit_exceeded",
		    "borrowed scalar loops retain the governed execution fallback");
		Vm.SetExecutionLimits({});
		const auto LocalCapture = Index(*Compiled.Module, "CallLocalCapture", 1);
		const auto AliasedCapture = Index(*Compiled.Module, "CallAliasedCapture", 1);
		const auto ReadOnlyCapture = Index(*Compiled.Module, "CallReadOnlyCapture", 1);
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			Vm.SetExecutionBackend(Mode);
			Vm.ResetJitStats();
			Require(Vm.ExecuteFunction(*Compiled.Module, LocalCapture, {std::int32_t{9}}, nullptr, &Result) &&
			    std::get<std::int32_t>(Result) == 20, "inlined closure updates the original local");
			if (Mode == EExecutionBackend::Jit && Test::SupportsAsmJitControlFlow(JitFactory->GetDescription()))
			{
				const auto LocalStats = Vm.GetJitStats();
				Require(LocalStats.NativeCfgExecutions == 1 && LocalStats.Fallbacks == 0,
				    "non-escaping scalar reference capture runs without a VM bridge");
			}
			Require(Vm.ExecuteFunction(*Compiled.Module, AliasedCapture, {std::int32_t{9}}, nullptr, &Result) &&
			    std::get<std::int32_t>(Result) == 100, "value argument snapshots the captured local before mutation");
			Require(Vm.ExecuteFunction(*Compiled.Module, ReadOnlyCapture, {std::int32_t{-7}}, nullptr, &Result) &&
			    std::get<std::int32_t>(Result) == -7, "read-only captures resolve the original local");
			Require(!Vm.ExecuteFunction(*Compiled.Module, LocalCapture,
			    {std::numeric_limits<std::int32_t>::max()}, nullptr, &Result) &&
			    Vm.GetError().MessageId == "diag.integer_overflow", "inlined closure preserves overflow checks");
			Vm.SetExecutionLimits({1, 0});
			Require(!Vm.ExecuteFunction(*Compiled.Module, LocalCapture, {std::int32_t{9}}, nullptr, &Result) &&
			    Vm.GetError().MessageId == "diag.runtime_execution_instruction_limit_exceeded",
			    "governed execution charges the original closure instructions");
			Vm.SetExecutionLimits({});
		}
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			Vm.SetExecutionBackend(Mode);
			Vm.ResetJitStats();
			Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "Widened", 1),
			    {std::int32_t{-5}}, nullptr, &Result), Vm.GetError().Message);
			Require(std::get<std::int64_t>(Result) == 2999998500ll, "fused local addition sign-extends its source");
			if (Mode == EExecutionBackend::Jit && NativeX64)
			{
				Require(Vm.GetJitStats().NativeCfgExecutions == 1, "eligible fused local widening runs native");
			}
			Require(!Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "Overflow", 1),
			    {std::int32_t{1}}, nullptr, &Result) && Vm.GetError().MessageId == "diag.integer_overflow",
			    "fused local widening preserves signed overflow");
			Vm.ResetJitStats();
			Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "WidenedUnsigned", 1),
			    {std::uint32_t{4294967295u}}, nullptr, &Result), Vm.GetError().Message);
			Require(std::get<std::uint64_t>(Result) == 9223373325344964308ull,
			    "fused unsigned widening preserves both high bits");
			if (Mode == EExecutionBackend::Jit && NativeX64)
			{
				Require(Vm.GetJitStats().NativeCfgExecutions == 1, "eligible unsigned widening runs native");
			}
			for (const auto Trips : {0, 100000})
			{
				Output.str({});
				Vm.ResetJitStats();
				Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "MixedRegion", 1),
				    {std::int32_t{Trips}}, nullptr, &Result), Vm.GetError().Message);
				Require(Output.str() == (Trips == 0 ? "done 0\n" : "done 299995\n"), "numeric region preserves formatting");
				if (Mode == EExecutionBackend::Jit && NativeX64 && Trips != 0)
				{
					Require(Vm.GetJitStats().NativeTypedLoopExecutions == 1, "numeric region enters native code");
					const auto Trace = Vm.GetJitDiagnostics();
					const auto Function = Index(*Compiled.Module, "MixedRegion", 1);
					Require(std::any_of(Trace.Sites.begin(), Trace.Sites.end(), [&](const auto& Site)
					{
						return Site.FunctionIndex == Function && Site.Kind == EJitSiteKind::TypedLoop &&
						    Site.Outcomes[static_cast<std::size_t>(EJitSiteOutcome::Native)] == 1;
					}), "the loop site reports its actual native execution independently of function dispatch");
				}
			}
			int PreviousCalls = 0, ReplacementCalls = 0;
			auto State = std::make_shared<int>(0);
			std::weak_ptr<int> PreviousState = State;
			Vm.SetMutationCallback([&, State](const FMutationEvent& Event)
			{
				const auto* Value = Event.Value ? std::get_if<std::int32_t>(Event.Value) : nullptr;
				if (!Value || *Value != 3) return;
				++PreviousCalls;
				Vm.SetMutationCallback([&](const FMutationEvent& Next)
				{
					const auto* NextValue = Next.Value ? std::get_if<std::int32_t>(Next.Value) : nullptr;
					Require(NextValue && *NextValue == 4, "replacement observes the next write");
					++ReplacementCalls;
					Vm.SetMutationCallback({});
				});
				Require(!PreviousState.expired(), "replaced callback stays alive through its invocation");
			});
			State.reset();
			Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "SetFields"), {}, nullptr, &Result),
			    Vm.GetError().Message);
			Require(PreviousState.expired() && PreviousCalls == 1 && ReplacementCalls == 1,
			    "observer may replace or unregister itself without duplicate writes");
			Vm.ResetJitStats();
			Require(Vm.ExecuteFunction(*Compiled.Module, Index(*Compiled.Module, "MapRegion", 1),
			    {std::int32_t{10000}}, nullptr, &Result) && std::get<std::int32_t>(Result) == 49995000,
			    "local map insertion and lookup preserve the scalar result");
			if (Mode == EExecutionBackend::Jit && NativeX64)
			{
				Require(Vm.GetJitStats().NativeTypedLoopExecutions == 1,
				    "a scalar comparison outside the map loop preserves the native plan");
			}
		}
		const auto Answer = Index(*Compiled.Module, "answer");
		if (NativeX64)
		{
			Vm.SetExecutionBackend(EExecutionBackend::Jit);
			for (const auto SiteLimit : {std::size_t{16}, std::size_t{1}})
			{
				Policy.Diagnostics.MaxSites = SiteLimit;
				Vm.SetJitPolicy(Policy);
				auto Boxed = std::make_shared<FDynamicArray>();
				auto Compact = std::make_shared<FDynamicArray>();
				for (const auto& Array : {Boxed, Compact})
				{
					Array->TypeName = "array<int>";
					Array->ElementTypeName = "int";
				}
				Boxed->Elements.emplace_back(std::int32_t{33});
				Require(Compact->EnableScalarStorage(), "prepare compact array");
				Vm.ResetJitStats();
				const auto Entry = Index(*Compiled.Module, "IndependentPush", 3);
				Require(Vm.ExecuteFunction(*Compiled.Module, Entry,
				    {Boxed, Compact, std::int32_t{128}}, nullptr, &Result), Vm.GetError().Message);
				Require(Boxed->Elements.size() == 129 && Compact->ElementCount() == 128 &&
				    Vm.GetJitStats().NativeTypedLoopExecutions == 1,
				    "a boxed array guard cannot disable the later independent native loop");
				const auto Trace = Vm.GetJitDiagnostics();
				const auto Count = [&](const EJitSiteOutcome Outcome)
				{
					return std::count_if(Trace.Sites.begin(), Trace.Sites.end(), [&](const auto& Site)
					{
						return Site.Kind == EJitSiteKind::TypedLoop && Site.FunctionIndex == Entry &&
						    Site.Outcomes[static_cast<std::size_t>(Outcome)] != 0;
					});
				};
				Require(Count(EJitSiteOutcome::Declined) == 1 &&
				    (SiteLimit == 1 ? Trace.DroppedRecords > 0 : Count(EJitSiteOutcome::Native) == 1),
				    "site trace records the failed binding and retains a bounded native outcome");
			}
			Policy.Diagnostics.MaxSites = 32;
		}
		FJitResourceLimits TinyBudget;
		TinyBudget.RetainedBytes = 1;
		Require(Vm.SetJitResourceLimits(TinyBudget, Error), Error);
		Vm.ResetJitStats();
		Require(Vm.ExecuteFunction(*Compiled.Module, Answer, {}, nullptr, &Result), Vm.GetError().Message);
		const auto Limited = Vm.GetJitDiagnostics();
		Require(Limited.Functions.size() == 1 && Limited.Functions[0].Calls == 1 &&
		    Limited.Functions[0].PlannedKind == EJitExecutionKind::Unknown &&
		    Limited.Functions[0].Fallbacks[static_cast<std::size_t>(EJitFallbackReason::ResourceBudget)] == 1 &&
		    Vm.GetJitStats().CompileAttempts == 0 && Vm.GetJitStats().CacheCapacitySkips == 1,
		    "minimum metadata budget has a reason without a compiled plan");
		Require(Vm.SetJitResourceLimits({}, Error), Error);
		Require(Vm.ExecuteFunction(*Compiled.Module, Answer, {}, nullptr, &Result), Vm.GetError().Message);
		Require(Vm.GetJitStats().CompileAttempts != 0 &&
		    Vm.GetJitDiagnostics().Functions[0].Fallbacks[static_cast<std::size_t>(EJitFallbackReason::ResourceBudget)] == 0,
		    "restoring the budget allows compilation and retires the previous rejection");
		std::shared_ptr<const FBytecodeModule> Owner = std::move(Compiled.Module);
		FJitProgramView View{Owner.get(), Owner, {91, 1, 1}};
		auto Cache = FJitBackendCache::Create(JitFactory, View, {}, {}, JitFactory->GetDescription().RequiredServices, Error);
		Require(!!Cache, Error);
		Require(Cache->EnsureCompiled(Index(*Owner, "answer")) == EJitCompilationResult::Ready
			&& (!NativeCode || Cache->GetFunctionFallbackReason(Index(*Owner, "answer")) == EJitFallbackReason::None), "native plan has no fallback reason");
		for (const auto Case : {std::pair{"Reference", EJitFallbackReason::ReferenceParameter}, std::pair{"Protected", EJitFallbackReason::ExceptionHandling}})
		{
			const auto Function = Index(*Owner, Case.first, Case.second == EJitFallbackReason::ReferenceParameter ? 1 : 0);
			Require(Cache->EnsureCompiled(Function) == EJitCompilationResult::Ready, "fallback plan is ready");
			Require(Cache->GetFunctionFallbackReason(Function) == Case.second && !Cache->GetFunctionReason(Function).empty(), "ready VM plan retains its reason");
		}
		const char* Source = R"VS(
import "attribute.vs";
int depth=0;int reads=0;
int Read(){try{depth++;reads++;return reads;}finally{depth--;}}
void main(){std::attribute<int> value=std::attribute<int>();value.bind(Read);
int total=0;int output=0;for(int i=0;i<32;i++){if(value.try_get(ref output))total+=output;}
assert(total==528&&reads==32&&depth==0);}
)VS";
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			auto Program = VeroScriptCompile::CompileSource(Source, "attribute-diagnostics.vs", Options);
			Require(!!Program.Module, Program.Error.Message);
			Vm.SetExecutionBackend(Mode); Vm.SetJitPolicy(Policy);
			Require(Vm.Execute(*Program.Module, ERunMode::Script), Vm.GetError().Message);
			const auto Snapshot = Vm.GetJitDiagnostics();
			Require(!Snapshot.Functions.empty(), "VM and JIT entries remain queryable");
			bool Found = false;
			for (const auto& Item : Snapshot.Functions)
			{
				Require(Item.Calls == Item.Returned + Item.ControlTransfers + Item.Failures, "outcome partition");
				if (Item.FunctionIndex == Index(*Program.Module, "Read"))
				{
					Found = true; Require(Item.Calls == 32, "getter evaluation count");
					if (Mode != EExecutionBackend::Vm)
					{
						Require(Item.Fallbacks[static_cast<std::size_t>(EJitFallbackReason::ExceptionHandling)] == 32, "finally fallback attribution");
					}
				}
			}
			Require(Found, "getter trace missing");
			Policy.Diagnostics = {1, 16, false}; Vm.SetJitPolicy(Policy);
			Require(Vm.Execute(*Program.Module, ERunMode::Script), Vm.GetError().Message);
			const auto Bounded = Vm.GetJitDiagnostics();
			Require(Bounded.Functions.size() <= 1 && Bounded.DroppedRecords > 0, "bounded trace");
			for (const auto &Item : Bounded.Functions)
			{
				Require(Item.InclusiveNanoseconds == 0, "timing disabled");
			}
			Policy.Diagnostics = {}; Vm.SetJitPolicy(Policy); Vm.ResetJitStats();
			Require(Vm.Execute(*Program.Module, ERunMode::Script) && Vm.GetJitDiagnostics().Functions.empty(), "disabled trace");
			Policy.Diagnostics = {32, 32, true};
		}
		auto Captured = VeroScriptCompile::CompileSource(R"VS(
void main(){int state=0;fn()->int first=[&state]()->int{state+=2;return state;};
fn()->int second=[&state]()->int{state+=3;return state;};
assert(first()==2);assert(second()==5);assert(first()==7);assert(state==7);}
)VS", "reference-scalar-diagnostics.vs", Options);
		Require(!!Captured.Module, Captured.Error.Message);
		Vm.SetExecutionBackend(EExecutionBackend::Vm); Vm.SetJitPolicy(Policy);
		Require(Vm.Execute(*Captured.Module, ERunMode::Script), Vm.GetError().Message);
		std::size_t ScalarCaptures = 0;
		for (const auto &Item : Vm.GetJitDiagnostics().Functions)
		{
			if (!Captured.Module->Functions[Item.FunctionIndex].Captures.empty())
			{
				ScalarCaptures += Item.Executions[static_cast<std::size_t>(EJitExecutionKind::VmScalar)];
			}
		}
		Require(ScalarCaptures == 3, "shared reference getters use the bounded scalar plan");
		auto Interrupted = VeroScriptCompile::CompileSource(
			"void main(){try{while(true){}}finally{print(\"cleanup\");}}", "diagnostic-cleanup.vs", Options);
		Require(!!Interrupted.Module, Interrupted.Error.Message);
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			Vm.SetExecutionBackend(Mode);
			std::uint64_t ExpectedCount = 0;
			std::string ExpectedError;
			for (const bool Trace : {false, true})
			{
				Policy.Diagnostics = Trace ? FJitDiagnosticOptions{64, 128, true} : FJitDiagnosticOptions{};
				Vm.SetJitPolicy(Policy);
				FExecutionLimits Limits; Limits.MaxInstructions = 20; Vm.SetExecutionLimits(Limits);
				Output.str({}); Output.clear();
				Require(!Vm.Execute(*Interrupted.Module, ERunMode::Script) && !Vm.RequiresReset()
					&& Output.str() == "cleanup\n", "diagnostics preserve bounded interruption cleanup");
				if (!Trace)
				{
					ExpectedCount = Vm.GetExecutedInstructionCount();
					ExpectedError = Vm.GetError().Message;
				}
				else
				{
					Require(Vm.GetExecutedInstructionCount() == ExpectedCount && Vm.GetError().Message == ExpectedError,
						"diagnostics preserve the original limit and error");
					std::size_t Failures = 0;
					for (const auto &Item : Vm.GetJitDiagnostics().Functions)
					{
						Failures += Item.Failures;
					}
					Require(Failures > 0, "interrupted entries report failure");
				}
			}
		}
		Vm.SetExecutionLimits({});
		auto Caught = VeroScriptCompile::CompileSource(
			"void Thrower(){throw 7;}void main(){try{Thrower();}catch(int value){assert(value==7);}}", "diagnostic-transfer.vs", Options);
		Require(!!Caught.Module, Caught.Error.Message);
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			Vm.SetExecutionBackend(Mode);
			Require(Vm.Execute(*Caught.Module, ERunMode::Script), Vm.GetError().Message);
			bool FoundTransfer = false;
			for (const auto &Item : Vm.GetJitDiagnostics().Functions)
			{
				if (Item.FunctionIndex == Index(*Caught.Module, "Thrower"))
				{
					FoundTransfer = Item.Calls == 1 && Item.ControlTransfers == 1 && Item.Returned == 0;
				}
			}
			Require(FoundTransfer, "caught throw preserves the callee control-transfer outcome");
		}
		auto Deep = VeroScriptCompile::CompileSource(
			"int Fail(int n){if(n==0){throw 9;}return Fail(n-1);}void main(){try{Fail(80);}catch(int value){assert(value==9);}}",
			"diagnostic-deep-transfer.vs", Options);
		Require(!!Deep.Module, Deep.Error.Message);
		for (const auto Mode : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
		{
			Vm.SetExecutionBackend(Mode);
			for (const std::size_t Depth : {std::size_t{128}, std::size_t{8}})
			{
				Policy.Diagnostics = {64, Depth, true}; Vm.SetJitPolicy(Policy);
				Require(Vm.Execute(*Deep.Module, ERunMode::Script), Vm.GetError().Message);
				const auto Snapshot = Vm.GetJitDiagnostics();
				bool Found = false;
				for (const auto &Item : Snapshot.Functions)
				{
					if (Item.FunctionIndex == Index(*Deep.Module, "Fail", 1))
					{
						Found = Item.ControlTransfers == (Depth == 128 ? 81 : 7) && Item.Calls == Item.ControlTransfers;
					}
				}
				Require(Found && (Depth == 128 ? Snapshot.DroppedRecords == 0 : Snapshot.DroppedRecords > 0),
					"deep unwinding and capacity drops preserve recorded outcomes");
			}
		}
		std::cout << "JIT diagnostics and attribute execution passed\n";
		return 0;
	}
	catch (const std::exception &Exception)
	{
		std::cerr << Exception.what() << '\n';
		return 1;
	}
}
