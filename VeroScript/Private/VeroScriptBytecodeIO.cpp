// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptBytecodeIO.h"
#include "Processing/VeroScriptSourceMetadataIO.h"
#include "TypeSupport/VeroScriptRuntimeTypeScope.h"
#include "TypeSupport/VeroScriptTemplateMetadataValidation.h"

#include "VeroScriptBuiltins.h"
#include "VeroScriptMemory.h"
#include "VeroScriptNative.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptPath.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptMethodKey.h"
#include "VeroScriptModuleMeta.h"
#include "VeroScriptStandardLibrary.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <new>
#include <stdexcept>
#include <unordered_set>
#include <vector>
#include <type_traits>

namespace VeroScript
{
#include "Internal/BytecodeIODetail.inl"
#include "Internal/BytecodeIOValidate.inl"
#include "Internal/BytecodeIOWriter.inl"
#include "Internal/BytecodeIOReader.inl"
}
