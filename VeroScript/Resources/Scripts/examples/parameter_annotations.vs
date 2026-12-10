// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// parameter_annotations.vs - enum member and callable parameter prefix annotations with reflection.

enum class Mode
{
	Label(text="fast") Fast = 1,
	@Label(text="quick") Quick = 1
};

int scale_value(@Range(min=0, max=100) int percent, Unit(name="step") int step = 1)
{
	return percent * step;
}

class Sampler
{
public:
	int apply(@Clamp(min=0, max=10) int input) const
	{
		return input * 2;
	}
};

void main()
{
	print("value={}", scale_value(25, 2));

	type<Mode> modeType = type<Mode>();
	enum_member_info<Mode> fastInfo = enum_member_info<Mode>(modeType.qualified_name, 0);
	enum_member_info<Mode> quickInfo = enum_member_info<Mode>(modeType.qualified_name, 1);
	print("enum={} {}", fastInfo.has_annotation("Label"), quickInfo.has_annotation("Label"));

	module_info mod = module_info();
	for (int i = 0; i < mod.function_count(); i++)
	{
		function_info fnMeta = function_info(i);
		if (fnMeta.name() == "scale_value")
		{
			source_node_info decl = fnMeta.declaration();
			source_node_info p0 = decl.parameter(0);
			source_node_info p1 = decl.parameter(1);
			print("fn params={} {} {}", decl.parameter_count(), p0.annotation(0).name(), p1.annotation(0).name());
		}
	}

	type<Sampler> samplerType = type<Sampler>();
	method_info<Sampler> applyInfo = method_info<Sampler>(samplerType.qualified_name, 0);
	source_node_info methodDecl = applyInfo.declaration();
	print("method param={} {}", methodDecl.parameter_count(), methodDecl.parameter(0).annotation(0).name());
}
