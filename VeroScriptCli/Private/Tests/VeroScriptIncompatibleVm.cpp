// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptVmModule.h"
#include <cstring>

#if defined(_MSC_VER) && defined(_M_IX86)
#pragma comment(linker, "/EXPORT:veroscript_vm_query=_veroscript_vm_query")
#endif

extern "C" VEROSCRIPT_JIT_MODULE_EXPORT std::uint32_t VEROSCRIPT_JIT_MODULE_CALL veroscript_vm_query(
    std::uint32_t CoreVersion, std::uint32_t DescriptorSize, void* OutDescriptor) noexcept
{
	if (CoreVersion != VeroScript::VEROSCRIPT_VERSION_CODE ||
	    DescriptorSize != sizeof(VeroScript::FVmModuleDescriptor) || !OutDescriptor)
	{
		return 0;
	}
	// Pass the descriptor layout and product gates, then fail the VM ABI gate.
	VeroScript::FVmModuleDescriptor Descriptor;
	std::memcpy(Descriptor.Abi, "fixture.incompatible", sizeof("fixture.incompatible"));
	std::memcpy(OutDescriptor, &Descriptor, sizeof(Descriptor));
	return 1;
}
