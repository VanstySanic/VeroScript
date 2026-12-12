// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptJsonModule.h"
#include "VeroScriptNativeExtensionLoader.h"
#include "VeroScriptCompile.h"
#include "VeroScriptVm.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptPackage.h"
#include "VeroScriptPath.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <sstream>
#include <chrono>
#include <vector>

using namespace VeroScript;
static std::shared_ptr<const IJitBackendFactory> TestFactory;

static bool Run(FNativeExtensionQuery Query, const std::string& Dynamic, std::string_view Source = {},
	bool bExpectFailure = false, const std::string& SourceLabel = {}, bool Library = false, bool Plain = false,
	std::string_view ExpectedCompileError = {}, std::string_view ExpectedRuntimeId = {})
{
	std::string Error;
	FNativeExtensionLoadOptions LoadOptions;
	LoadOptions.ContentIdentity = Json::GetImplementationIdentity();
	auto Extension = Query ? QueryNativeExtension(Query, {}, Error, LoadOptions) : LoadNativeExtension(Dynamic, Error);
	FNativeExtensionRegistry Registry;
	FNativeExtensionRegistrationOptions Registration;
	Registration.Origin.ProviderId = "json";
	if (!Extension || !Registry.Add(Extension, Registration, Error))
	{
		std::cerr << Error << '\n';
		return false;
	}
	FModuleEnvironmentDesc Desc;
	Desc.EntryOwnerId = "project";
	Desc.Scopes = {{"project", {"json"}}, {"json", {}}};
	const auto Root = SourceLabel.empty() ? PathUtil::ToUtf8(std::filesystem::current_path())
										  : PathUtil::ToUtf8(PathUtil::FromUtf8(SourceLabel).parent_path());
	Desc.SourceRoots = {{Root, "project"}};
	const auto PackageRoot = PathUtil::ToUtf8(std::filesystem::current_path() / "json-library-mapping-fixture");
	if (Library)
	{
		std::filesystem::create_directories(PathUtil::FromUtf8(PackageRoot));
		Desc.SourceRoots.push_back({PackageRoot, "project"});
	}
	Desc.Bindings = Registry.GetBindings();
	Desc.CompileProcessing.Registry = Registry.GetProcessors();
	Desc.AvailableDependencies = Registry.GetDependencies();
	Desc.Owners = Registry.GetOwners();
	auto Environment = FModuleEnvironment::Create(std::move(Desc), Error);
	if (!Environment)
	{
		std::cerr << Error << '\n';
		return false;
	}
	FCompileOptions Options;
	VeroScript::Test::Configure(Options);
	Options.ModuleEnvironment = Environment;
	if (Source.empty() && !Library)
	{
		const auto Legacy = VeroScriptCompile::CompileSource(
		    "int main() { return json::parse(\"1\").kind(); }", Root + "/json-legacy-name.vs", Options);
		if (Legacy.bSuccess)
		{
			std::cerr << "The legacy JSON script namespace resolved\n";
			return false;
		}
	}
	const auto Contract = R"(
bool continue_event(VS::Json::event event) { return true; }
bool pause_event(VS::Json::event event) { return false; }
int main()
{
	VS::Json::value a = VS::Json::parse("{\"answer\":42}");
	VS::Json::value b = a;
	b.set("answer", VS::Json::from_int(7));
	if (a.get("answer").as_int64() != 42) return 1;
	if (b.get("answer").as_int64() != 7) return 2;
	VS::Json::error e = VS::Json::error();
	if (VS::Json::try_parse("{", ref a, ref e)) return 3;
	if (e.code() == 0) return 4;
	if (a.get("answer").as_int64() != 42) return 5;
	if (!VS::Json::from_number("1.0").equals(VS::Json::from_int(1))) return 6;
	VS::Json::document d = VS::Json::document();
	d.set(a);
	VS::Json::document p = VS::Json::patch(d, VS::Json::parse("[{\"op\":\"remove\",\"path\":\"\"}]"));
	if (p.has_value()) return 7;
	if (VS::Json::resolve(d, "/answer").as_int64() != 42) return 8;
	VS::Json::value list = VS::Json::array();
	list.push(VS::Json::from_int(17));
	if (list.at(0).as_int64() != 17) return 9;
	list.insert(0, VS::Json::from_null());
	list.remove_at(1);
	if (list.size() != 1 || list.at(0).kind() != 0) return 10;
	VS::Json::builder builder = VS::Json::object_builder();
	VS::Json::builder alias = builder;
	builder.reserve(20);
	alias.set("x", VS::Json::from_number("18446744073709551615"));
	if (builder.size() != 1 || builder.capacity() < 20) return 11;
	VS::Json::value built = builder.finish();
	if (built.get("x").number_text() != "18446744073709551615") return 12;
	if (built.keys().at(0).as_string() != "x") return 13;
	alias.reset_array();
	builder.push(VS::Json::from_bool(true));
	if (!alias.finish().at(0).as_bool()) return 14;
	VS::Json::reader reader = VS::Json::make_reader();
	VS::Json::writer writer = VS::Json::make_writer();
	if (reader.feed("[1]", true) != 1 || reader.state() != 1) return 15;
	if (!writer.write(reader.event())) return 16;
	if (reader.feed("1]", true) != 1 || reader.event().text() != "1") return 17;
	if (!writer.write(reader.event())) return 18;
	if (reader.feed("]", true) != 1 || !writer.write(reader.event())) return 19;
	if (reader.feed("", true) != 0 || reader.state() != 2) return 20;
	writer.finish();
	if (writer.state() != 2 || writer.take() != "[1]" || writer.take() != "") return 21;
	reader.reset();
	reader.feed("!", true);
	if (reader.state() != 3 || reader.error().message_id() == "") return 22;
	VS::Json::pointer pointer = VS::Json::compile_pointer("#/answer", true);
	if (pointer.resolve(d).as_int64() != 42) return 23;
	reader.reset();
	if (reader.visit("[1]", true, pause_event) != 1 || reader.state() != 1) return 24;
	if (reader.visit("1]", true, continue_event) != 2 || reader.state() != 2) return 25;
	VS::Json::parse_options options = VS::Json::parse_options();
	options.set_duplicate_keys(2);
	VS::Json::parse_options other_options = options;
	other_options.set_duplicate_keys(0);
	if (options.duplicate_keys() != 2 || other_options.duplicate_keys() != 0) return 26;
	if (VS::Json::parse_with_options("{\"x\":1,\"x\":2}", options).get("x").as_int64() != 2) return 27;
	if (VS::Json::try_parse_with_options("{\"x\":1,\"x\":2}", ref a, ref e, other_options)) return 28;
	VS::Json::limits limits = options.limits();
	limits.set_input_bytes(2);
	options.set_limits(limits);
	if (VS::Json::try_parse_with_options("null", ref a, ref e, options) || e.code() == 0) return 29;
	if (options.limits().input_bytes() != 2 || other_options.limits().input_bytes() == 2) return 30;
	VS::Json::write_options output_options = VS::Json::write_options();
	output_options.set_sort_keys(true);
	string encoded = "unchanged";
	if (!VS::Json::try_write_with_options(VS::Json::parse("{\"b\":1,\"a\":2}"), ref encoded, ref e, output_options)) return 31;
	if (encoded != "{\"a\":2,\"b\":1}" || e.code() != 0) return 32;
	if (VS::Json::parse(encoded).write_with_options(output_options) != encoded) return 33;
	limits.set_output_bytes(1);
	output_options.set_limits(limits);
	if (VS::Json::try_write_with_options(a, ref encoded, ref e, output_options) || encoded != "{\"a\":2,\"b\":1}") return 34;
	VS::Json::value number = VS::Json::from_int(77);
	if (VS::Json::try_number("+1", ref number, ref e) || number.as_int64() != 77) return 35;
	if (!VS::Json::try_number("1.0", ref number, ref e) || e.code() != 0) return 36;
	int64 integer = 123;
	if (!VS::Json::try_as_int64(number, ref integer, ref e) || integer != 1) return 37;
	if (VS::Json::try_as_int64(VS::Json::from_number("1.5"), ref integer, ref e) || integer != 1) return 38;
	double floating = 99.0;
	if (VS::Json::try_as_double_exact(VS::Json::from_number("0.1"), ref floating, ref e) || floating != 99.0) return 39;
	if (!VS::Json::try_as_double(VS::Json::from_number("0.1"), ref floating, ref e)) return 40;
	bool boolean = false;
	if (!VS::Json::try_as_bool(VS::Json::from_bool(true), ref boolean, ref e) || !boolean) return 41;
	if (!VS::Json::try_as_string(VS::Json::from_string("ok"), ref encoded, ref e) || encoded != "ok") return 42;
	if (!VS::Json::try_resolve(d, "/answer", ref number, ref e) || number.as_int64() != 42) return 43;
	if (VS::Json::try_resolve(d, "/absent", ref number, ref e) || number.as_int64() != 42) return 44;
	if (!VS::Json::try_patch(d, VS::Json::parse("[]"), ref p, ref e) || !p.has_value()) return 45;
	if (VS::Json::try_patch(d, VS::Json::parse("[{\"op\":\"remove\",\"path\":\"/absent\"}]"), ref p, ref e)) return 46;
	if (p.get().get("answer").as_int64() != 42 || e.patch_operation() != 0) return 47;
	if (!VS::Json::try_merge_patch(a, VS::Json::parse("null"), ref number, ref e) || number.kind() != 0) return 48;
	options.set_duplicate_keys(3);
	limits.set_input_bytes(1024);
	options.set_limits(limits);
	reader = VS::Json::make_reader_with_options(options);
	if (reader.visit("{\"x\":1,\"x\":2}", true, continue_event) != 13 || reader.state() != 2) return 49;
	VS::Json::parse_options dom_only_first = VS::Json::parse_options();
	dom_only_first.set_duplicate_keys(1);
	VS::Json::reader reject_stream_first = VS::Json::make_reader_with_options(dom_only_first);
	if (reject_stream_first.feed("{\"k\":1,\"k\":2}", true) != 0 || reject_stream_first.state() != 3 || reject_stream_first.error().code() == 0) return 57;
	VS::Json::parse_options dom_only_last = VS::Json::parse_options();
	dom_only_last.set_duplicate_keys(2);
	VS::Json::reader reject_stream_last = VS::Json::make_reader_with_options(dom_only_last);
	if (reject_stream_last.visit("{\"k\":1,\"k\":2}", true, continue_event) != 0 || reject_stream_last.state() != 3 || reject_stream_last.error().code() == 0) return 58;
	if (VS::Json::parse_with_options("{\"k\":1,\"\\u006b\":2}", dom_only_first).get("k").as_int64() != 1) return 59;
	if (VS::Json::parse_with_options("{\"k\":1,\"\\u006b\":2}", dom_only_last).get("k").as_int64() != 2) return 60;
	VS::Json::limits zero_token_limits = VS::Json::limits();
	zero_token_limits.set_token_bytes(0);
	VS::Json::parse_options zero_token_opts = VS::Json::parse_options();
	zero_token_opts.set_limits(zero_token_limits);
	VS::Json::value zero_val = VS::Json::from_int(7);
	VS::Json::error zero_err = VS::Json::error();
	if (VS::Json::try_parse_with_options("0", ref zero_val, ref zero_err, zero_token_opts) || zero_err.code() == 0 || zero_val.as_int64() != 7) return 61;
	VS::Json::reader zero_reader = VS::Json::make_reader_with_options(zero_token_opts);
	if (zero_reader.feed("0", true) != 0 || zero_reader.state() != 3 || zero_reader.error().code() == 0) return 62;
	output_options = VS::Json::write_options();
	output_options.set_pretty(true);
	output_options.set_indent(1);
	writer = VS::Json::make_writer_with_options(output_options);
	writer.write(VS::Json::make_event(0, "", false));
	writer.write(VS::Json::make_event(5, "", false));
	writer.write(VS::Json::make_event(1, "", false));
	writer.finish();
	if (writer.take() != "[\n null\n]") return 50;
)"
#if VEROSCRIPT_JSON_HAS_SCHEMA
R"(
	VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"type\":\"integer\",\"maximum\":9007199254740992}"));
	if (!schema.compiled() || !schema.is_valid(VS::Json::from_int(1)) || schema.is_valid(VS::Json::from_number("9007199254740993.0"))) return 51;
	VS::Json::schema_report report = schema.validate(VS::Json::from_string("bad"));
	if (report.valid() || report.truncated() || report.size() != 1 || report.issue(0).get("keyword").as_string() != "type") return 52;
	if (VS::Json::try_compile_schema(VS::Json::parse("{\"type\":12}"), ref schema, ref e) || e.message_id() != "json.schema" || !schema.compiled()) return 53;
	if (!VS::Json::try_validate_schema(schema, VS::Json::from_number("1.0"), ref report, ref e) || !report.valid() || e.code() != 0) return 54;
	VS::Json::schema_options schema_options = VS::Json::schema_options();
	schema_options.set_retrieval_uri("https://example.test/root.json");
	VS::Json::schema_options schema_options_copy = schema_options;
	schema_options_copy.set_retrieval_uri("https://example.test/copy.json");
	if (schema_options.retrieval_uri() != "https://example.test/root.json") return 55;
	VS::Json::value resources = VS::Json::object();
	resources.set("https://example.test/types.json", VS::Json::parse("{\"type\":\"boolean\"}"));
	schema = VS::Json::compile_schema_with_options(VS::Json::parse("{\"$ref\":\"types.json\"}"), schema_options, resources);
	if (!schema.is_valid(VS::Json::from_bool(true)) || schema.is_valid(VS::Json::from_int(1))) return 56;
)"
#endif
R"(
	return 0;
}
)";

	std::string PackagedSource;
	if (Library)
	{
		std::ifstream Input(PathUtil::FromUtf8(Root) / "model.vs", std::ios::binary);

		std::string Model{std::istreambuf_iterator<char>(Input), std::istreambuf_iterator<char>()};
		Model += R"(
export struct PkgBox<T> {public: T payload;};
export template<typename T,int input,bool context> struct PkgValueBox {
public: T payload; int count=input; bool enabled=context;
};
export class PkgLexical {private:struct Hidden{int value=5;};public:struct Item{int value=17;};};
namespace PkgScope {export using Count=int64;export enum class Role{Read=1,Write=2};
export struct Record {public: Count count=23;Role role=PkgScope::Role::Read;};}
)";
		if (!Plain)
		{
			std::ifstream PolymorphicInput(
				PathUtil::FromUtf8(Root) / "Fixtures" / "polymorphic_model.vs", std::ios::binary);
			Model.append(std::istreambuf_iterator<char>(PolymorphicInput), std::istreambuf_iterator<char>());
			Model += R"(
@JsonFactory(type="PrivateFactory") export class PkgNeeds {public:int n;PkgNeeds(int value){n=value;}};
class PrivateFactory {public:static PkgNeeds create(VS::Json::value input,VS::Json::mapping_context context){return PkgNeeds(4);}};
)";
		}
		auto ProducerOptions = Options;
		if (Plain)
		{
			ProducerOptions.ModuleEnvironment.reset();
			ProducerOptions.Bindings = nullptr;
			auto EmptyProcessors = std::make_shared<FCompileProcessorRegistry>();
			EmptyProcessors->Freeze();
			ProducerOptions.CompileProcessing.Registry = std::move(EmptyProcessors);
		}
		auto Producer = VeroScriptCompile::CompileSource(Model, Root + "/model.vs", ProducerOptions);

		if (Producer.bSuccess)
		{
			bool Marked = false;
			for (const auto& D : Producer.PreparedProgram->GetDeclarations())
			{
				if (D.Name == "ImportedRecord")
				{
					for (const auto& A : D.Metadata.Annotations)
					{
						if (A.Name == "VeroJsonMappingIdentity" || A.Name == "@VeroJsonMappingIdentity")
						{
							Marked = true;
						}
					}
				}
			}
			if (Marked == Plain)
			{
				std::cerr << "JSON library producer processor profile mismatch\n";
				return false;
			}
		}
		FPackageBuildOptions Build;
		Build.Kind = EPackageKind::Library;
		Build.PackageName = "json-model";
		Build.bStripDebugInfo = true;
		std::vector<std::uint8_t> Bytes;
		if (!Producer.bSuccess || !BuildPackage(*Producer.Module, Build, Bytes, Error))
		{
			std::cerr << "JSON library producer: " << Producer.Error.Message << " " << Error << '\n';
			return false;
		}
		const auto Path = PathUtil::FromUtf8(PackageRoot) / "model.vslib";
		{
			std::ofstream Output(Path, std::ios::binary);
			Output.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
			if (!Output)
			{
				return false;
			}
		}
		PackagedSource = Source;
#if !VEROSCRIPT_JSON_HAS_SCHEMA
		{
			const std::string SchemaLine =
				"VS::Json::schema schema=VS::Json::compile_schema(VS::Json::converter<ImportedRecord>::schema());assert(schema.is_valid(data));";
			const auto Pos = PackagedSource.find(SchemaLine);
			if (Pos != PackagedSource.npos)
			{
				PackagedSource.replace(Pos, SchemaLine.size(), "assert(VS::Json::converter<ImportedRecord>::schema().kind()==5);");
			}
		}
#endif
		const auto ReturnAt = PackagedSource.find("return 0;");
		if (ReturnAt == PackagedSource.npos)
		{
			return false;
		}
		std::string Checks = R"(
 PkgBox<int> box=VS::Json::converter<PkgBox<int>>::read(VS::Json::parse("{\"payload\":31}"));assert(box.payload==31);
 PkgValueBox<string,7,true> value_box=VS::Json::converter<PkgValueBox<string,7,true>>::read(VS::Json::parse("{\"payload\":\"library\"}"));
 assert(value_box.payload=="library" && value_box.count==7 && value_box.enabled);
 VS::Json::value value_box_data=VS::Json::converter<PkgValueBox<string,7,true>>::write(ref value_box);
 assert(VS::Json::converter<PkgValueBox<string,7,true>>::schema().kind()==5 && value_box_data.get("count").as_int64()==7);
 PkgLexical::Item nested=PkgLexical::Item();assert(nested.value==17);
 PkgScope::Record scoped=VS::Json::converter<PkgScope::Record>::read(VS::Json::parse("{\"count\":33,\"role\":\"Write\"}"));assert(scoped.count==33 && scoped.role==PkgScope::Role::Write);
 assert(VS::Json::converter<PkgScope::Record>::schema().kind()==5);
)"
#if VEROSCRIPT_JSON_HAS_SCHEMA
R"(
 VS::Json::schema value_box_schema=VS::Json::compile_schema(VS::Json::converter<PkgValueBox<string,7,true>>::schema());
 assert(value_box_schema.is_valid(value_box_data));
 VS::Json::schema scoped_schema=VS::Json::compile_schema(VS::Json::converter<PkgScope::Record>::schema());assert(scoped_schema.is_valid(VS::Json::converter<PkgScope::Record>::write(ref scoped)));
)"
#endif
;
		if (!Plain)
		{
			Checks +=
				R"(PkgNeeds needs=VS::Json::converter<PkgNeeds>::read(VS::Json::parse("{\"n\":41}"));assert(needs.n==41);)";
			Checks += R"(
ImportedBase polymorphic=ImportedChild();
VS::Json::value envelope=VS::Json::converter<ImportedBase>::write(ref polymorphic);
ImportedBase restored=VS::Json::converter<ImportedBase>::read(envelope);
assert(restored.marker==12 && envelope.get("kind").as_string()=="child");
assert(VS::Json::converter<ImportedBase>::schema().kind()==5);
)"
#if VEROSCRIPT_JSON_HAS_SCHEMA
R"(
VS::Json::schema table_schema=VS::Json::compile_schema(VS::Json::converter<ImportedBase>::schema());assert(table_schema.is_valid(envelope));
)"
#endif
;
		}
		PackagedSource.insert(ReturnAt, Checks);

		const auto At = PackagedSource.find("model.vs");
		if (At == PackagedSource.npos)
		{
			return false;
		}
		PackagedSource.replace(At, 8, PathUtil::ToUtf8(Path));
		Source = PackagedSource;
	}
	auto Code = VeroScriptCompile::CompileSource(Source.empty() ? std::string_view(Contract) : Source,
		SourceLabel.empty() ? Root + "/json-binding-test.vs" : SourceLabel,
		Options);
	if (!Code.bSuccess)
	{
		if (!ExpectedCompileError.empty() && Code.Error.Message.find(ExpectedCompileError) != std::string::npos)
		{
			return true;
		}
		std::cerr << Code.Error.Location.FileLabel << ':' << Code.Error.Location.Line << ':'
				  << Code.Error.Location.Column << ' ' << Code.Error.Message << '\n';
		return false;
	}
	if (!ExpectedCompileError.empty())
	{
		std::cerr << "Expected compile rejection: " << ExpectedCompileError << '\n';
		return false;
	}
	// The compiler and extension registration are independent of the execution backend.
	// Run the same immutable module in a fresh VM for each requested mode.
	for (const auto Backend : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
	{
		if (Backend != EExecutionBackend::Vm && !TestFactory)
		{
			break;
		}
		std::ostringstream Output;
		VeroScriptVm Vm(Output);
		VeroScript::Test::Configure(Vm);
		Vm.SetExecutionBackend(Backend);
		if ((TestFactory && !Vm.SetJitBackendFactory(TestFactory, Error)) || !Vm.SetModuleEnvironment(Environment, Error))
		{
			std::cerr << Error << '\n';
			return false;
		}
		const bool Executed = Vm.Execute(*Code.Module, ERunMode::Script, {});
		const bool Passed = bExpectFailure
			? !Executed && !Vm.GetError().Message.empty() &&
			    (ExpectedRuntimeId.empty() ||
			        (Vm.GetError().MessageId == ExpectedRuntimeId && Vm.GetError().MessageArgs.size() == 2))
			: Executed && Vm.GetProcessExitCode() == 0;
		if (!Passed)
		{
			std::cerr << Vm.GetError().Location.Line << ':' << Vm.GetError().Location.Column << ' ' << Vm.GetError().Message
					  << ' ' << Error << " exit=" << Vm.GetProcessExitCode() << " backend=" << static_cast<int>(Backend) << '\n';
			return false;
		}
	}
	return true;
}

static bool ModuleBudget()
{
	const auto Base = std::filesystem::current_path() / ".tmp";
	std::filesystem::create_directories(Base);
	const auto Root =
		Base / ("json-module-budget-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (Root.parent_path() != Base || !std::filesystem::create_directory(Root))
	{
		return false;
	}
	struct FFixture
	{
		std::filesystem::path Root;
		~FFixture()
		{
			std::error_code Error;
			std::filesystem::remove_all(Root, Error);
		}
	} Fixture{Root};
	std::string Source;
	for (int I = 0; I < 80; ++I)
	{
		const auto Name = "part" + std::to_string(I) + ".vs";
		std::ofstream File(Root / Name, std::ios::binary);
		File << "export struct Budget" << I << "{public:int value=" << I << ";};\n";
		if (!File)
		{
			return false;
		}
		Source += "import \"" + Name + "\";\n";
	}
	Source += "int main(){Budget79 input=Budget79();VS::Json::value value=VS::Json::converter<Budget79>::write(ref input);"
			  "Budget79 output=VS::Json::converter<Budget79>::read(value);if(output.value!=79)return 1;return 0;}";
	if (!Run(Json::QueryModule, {}, Source, false, PathUtil::ToUtf8(Root / "main.vs")))
	{
		return false;
	}
	return true;
}

static int RunSuite(int Argc, char** Argv)
{
	if (Argc == 2 && std::string_view(Argv[1]) == "--module-budget")
	{
		return ModuleBudget() ? 0 : 1;
	}
	if (Argc > 1 && std::string_view(Argv[1]) == "--library")
	{
		if (Argc != 4)
		{
			return 1;
		}
		const auto Path = std::filesystem::absolute(PathUtil::FromUtf8(Argv[3])) / "import.vs";
		std::ifstream Input(Path, std::ios::binary);
		const std::string Source{std::istreambuf_iterator<char>(Input), std::istreambuf_iterator<char>()};
		if (Source.empty() || !Run(Json::QueryModule, {}, Source, false, PathUtil::ToUtf8(Path), true))
		{
			return 1;
		}
		if (std::string_view(Argv[2]) != "--static-only" && !Run(nullptr,
																PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[2]))),
																Source,
																false,
																PathUtil::ToUtf8(Path),
																true))
		{
			return 1;
		}
		if (!Run(Json::QueryModule, {}, Source, false, PathUtil::ToUtf8(Path), true, true))
		{
			return 1;
		}
		if (std::string_view(Argv[2]) != "--static-only" && !Run(nullptr,
																PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[2]))),
																Source,
																false,
																PathUtil::ToUtf8(Path),
																true,
																true))
		{
			return 1;
		}
		return 0;
	}

	const auto ClosureStatics = R"VS(
template<class T> class StaticJsonValue
{
public:
	static VS::Json::value value = VS::Json::parse("7");
};
VS::Json::value remember(int value)
{
	static VS::Json::value stored = VS::Json::parse("{\"calls\":0}");
	stored.set("calls", VS::Json::from_int(stored.get("calls").as_int64() + 1));
	stored.set("value", VS::Json::from_int(value));
	return stored;
}
int main()
{
	int total = 0;
	const int tag = 7;
	auto callback = [&sum = total, builder = VS::Json::array_builder(), tag](VS::Json::event event) mutable -> bool
	{
		static int calls = 0;
		builder.push(VS::Json::from_int(++calls));
		++sum;
		assert(tag == 7 && builder.size() == calls);
		return true;
	};
	auto alias = callback;
	VS::Json::reader reader = VS::Json::make_reader();
	reader.visit("[1]", true, callback);
	reader.reset();
	reader.visit("[2]", true, alias);
	assert(total == 6);
	VS::Json::value parsed = VS::Json::from_null();
	VS::Json::error error = VS::Json::error();
	auto parse = [&output = parsed, &failure = error]() -> bool
	{
		return VS::Json::try_parse("42", ref output, ref failure);
	};
	assert(parse() && parsed.as_int64() == 42);
	VS::Json::value first = remember(7);
	VS::Json::value second = remember(9);
	assert(first.get("value").as_int64() == 7 && second.get("value").as_int64() == 9);
	assert(first.get("calls").as_int64() == 1 && second.get("calls").as_int64() == 2);
	assert(StaticJsonValue<int>::value.as_int64() == 7);
	auto cached = StaticJsonValue<int>::value.as_int64();
	assert(cached == 7);
	return 0;
}
)VS";
	if (!Run(Json::QueryModule, {}, ClosureStatics) ||
		(Argc > 1 && std::string_view(Argv[1]) != "--static-only" &&
			!Run(nullptr, PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1]))), ClosureStatics)))
	{
		return 1;
	}
	if (!Run(Json::QueryModule, {}))
	{
		return 1;
	}
	const auto CallbackFailure = R"(
bool fail_event(VS::Json::event event) { assert(false); return true; }
int main() { VS::Json::reader r = VS::Json::make_reader(); r.visit("null", true, fail_event); return 0; }
)";
	const auto Reentrant = R"(
int main()
{
	VS::Json::reader r = VS::Json::make_reader();
	function(VS::Json::event)->bool callback = [&r](VS::Json::event e)->bool { r.reset(); return true; };
	r.visit("null", true, callback);
	return 0;
}

)";
	if (!Run(Json::QueryModule, {}, CallbackFailure, true) || !Run(Json::QueryModule, {}, Reentrant, true))
	{
		return 1;
	}
	const std::pair<std::string_view, std::string_view> Diagnostics[] = {
		{R"(int main(){VS::Json::parse("{");return 0;})", "json.syntax"},
		{R"(struct Item{public:int count=0;};int main(){VS::Json::converter<Item>::read(VS::Json::parse("{\"count\":\"bad\"}"));return 0;})",
			"json.type"},
#if VEROSCRIPT_JSON_HAS_SCHEMA
		{R"(int main(){VS::Json::compile_schema(VS::Json::parse("{\"type\":3}"));return 0;})", "json.schema"},
#endif
		{R"(int main(){VS::Json::mapping_options options=VS::Json::mapping_options();options.set_limits(0,1);return 0;})",
			"json.binding"}};
#if !VEROSCRIPT_JSON_HAS_SCHEMA
	// When VEROSCRIPT_JSON_BUILD_SCHEMA=OFF, compile_schema must be rejected at compile time
	// while converter<T>::schema() continues to produce a JSON schema document.
	{
		const auto MissingSchemaApi = R"(int main(){VS::Json::compile_schema(VS::Json::object());return 0;})";
		if (!Run(Json::QueryModule, {}, MissingSchemaApi, false, {}, false, false, "compile_schema"))
		{
			std::cerr << "Expected compile_schema to fail compilation when VEROSCRIPT_JSON_BUILD_SCHEMA=OFF\n";
			return 1;
		}
		const auto MappingSchemaOnly = R"(
struct LiteItem { public: int id = 1; string name = "ok"; };
int main() {
	VS::Json::value doc = VS::Json::converter<LiteItem>::schema();
	assert(doc.kind() == 5 && doc.get("$schema").kind() == 3);
	return 0;
}
)";
		if (!Run(Json::QueryModule, {}, MappingSchemaOnly, false))
		{
			std::cerr << "Expected converter<T>::schema() to work when VEROSCRIPT_JSON_BUILD_SCHEMA=OFF\n";
			return 1;
		}
	}
#endif
	for (const auto& Test : Diagnostics)
	{
		if (!Run(Json::QueryModule, {}, Test.first, true, {}, false, false, {}, Test.second) ||
			(Argc > 1 && std::string_view(Argv[1]) != "--static-only" &&
				!Run(nullptr,
					PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1]))),
					Test.first,
					true,
					{},
					false,
					false,
					{},
					Test.second)))
		{
			std::cerr << "JSON diagnostic metadata failed: " << Test.second << '\n';
			return 1;
		}
	}
	if (Argc > 1 && std::string_view(Argv[1]) != "--static-only" &&
		!Run(nullptr, PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1])))))
	{
		return 1;
	}
	if (Argc > 2)
	{
		const auto Entry = std::filesystem::absolute(PathUtil::FromUtf8(Argv[2]));
		std::vector<std::filesystem::path> Examples;
		for (const auto& File : std::filesystem::directory_iterator(Entry.parent_path()))
		{
			if (File.is_regular_file() && File.path().extension() == ".vs")
			{
				Examples.push_back(File.path());
			}
		}
		std::sort(Examples.begin(), Examples.end());
		for (const auto& File : Examples)
		{
			std::ifstream Input(File, std::ios::binary);
			std::string Example{std::istreambuf_iterator<char>(Input), std::istreambuf_iterator<char>()};
#if !VEROSCRIPT_JSON_HAS_SCHEMA
			if (Example.find("compile_schema") != std::string::npos)
			{
				continue;
			}
#endif
			if (Example.empty() || !Run(Json::QueryModule, {}, Example, false, PathUtil::ToUtf8(File)) ||
				(std::string_view(Argv[1]) != "--static-only" &&
					!Run(nullptr,
						PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1]))),
						Example,
						false,
						PathUtil::ToUtf8(File))))
			{
				return 1;
			}
		}
	}
	if (Argc > 3)
	{
		std::vector<std::filesystem::path> Fixtures;
		for (const auto& Entry : std::filesystem::directory_iterator(PathUtil::FromUtf8(Argv[3])))
		{
			if (Entry.is_regular_file() && Entry.path().extension() == ".vs")
			{
				Fixtures.push_back(Entry.path());
			}
		}
		std::sort(Fixtures.begin(), Fixtures.end());
		for (const auto& Path : Fixtures)
		{
			if (Path.filename() == "model.vs")
			{
				continue;
			}
			std::ifstream Input(Path, std::ios::binary);
			std::string Source{std::istreambuf_iterator<char>(Input), std::istreambuf_iterator<char>()};
#if !VEROSCRIPT_JSON_HAS_SCHEMA
			if (Source.find("compile_schema") != std::string::npos)
			{
				continue;
			}
#endif
			const auto Label = PathUtil::ToUtf8(std::filesystem::absolute(Path));
			if (Source.empty() || !Run(Json::QueryModule, {}, Source, false, Label) ||
				(std::string_view(Argv[1]) != "--static-only" &&
					!Run(nullptr, PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1]))), Source, false, Label)))
			{
				std::cerr << "JSON mapping fixture failed: " << Label << '\n';
				return 1;
			}
		}
		const auto NegativeRoot = PathUtil::FromUtf8(Argv[3]) / "Fixtures" / "Negative";
		for (const auto& Entry : std::filesystem::directory_iterator(NegativeRoot))
		{
			if (Entry.path().extension() != ".vs")
			{
				continue;
			}
			std::ifstream Input(Entry.path(), std::ios::binary);
			std::string Expected;
			std::getline(Input, Expected);
			constexpr std::string_view Prefix = "// expect: ";
			if (Expected.rfind(Prefix, 0) != 0)
			{
				return 1;
			}
			Expected.erase(0, Prefix.size());
			if (!Expected.empty() && Expected.back() == '\r')
			{
				Expected.pop_back();
			}
			std::string Source{std::istreambuf_iterator<char>(Input), std::istreambuf_iterator<char>()};
			const auto Label = PathUtil::ToUtf8(std::filesystem::absolute(Entry.path()));
			if (!Run(Json::QueryModule, {}, Source, false, Label, false, false, Expected) ||
				(std::string_view(Argv[1]) != "--static-only" &&
					!Run(nullptr,
						PathUtil::ToUtf8(std::filesystem::absolute(PathUtil::FromUtf8(Argv[1]))),
						Source,
						false,
						Label,
						false,
						false,
						Expected)))
			{
				std::cerr << "JSON negative fixture failed: " << Label << '\n';
				return 1;
			}
		}
	}
	std::cout << "JSON native registration and selected backend tests passed\n";
	return 0;
}

static int RunTests(int Argc, char** Argv)
{
	if (Argc >= 3 && std::string_view(Argv[Argc - 2]) == "--jit-backend")
	{
		std::string Error;
		TestFactory = LoadJitBackend(Argv[Argc - 1], Error);
		if (!TestFactory)
		{
			std::cerr << Error << '\n';
			return 1;
		}
		Argc -= 2;
	}
	return RunSuite(Argc, Argv);
}

#ifdef _WIN32
int wmain(int Argc, wchar_t** Argv)
{
	std::vector<std::string> Utf8;
	Utf8.reserve(Argc);
	for (int I = 0; I < Argc; ++I)
	{
		Utf8.push_back(PathUtil::ToUtf8(std::filesystem::path(Argv[I])));
	}
	std::vector<char*> Arguments;
	for (auto& Value : Utf8)
	{
		Arguments.push_back(Value.data());
	}
	return RunTests(Argc, Arguments.data());
}
#else
int main(int Argc, char** Argv)
{
	return RunTests(Argc, Argv);
}
#endif
