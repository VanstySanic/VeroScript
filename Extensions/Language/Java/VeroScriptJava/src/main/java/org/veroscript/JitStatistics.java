// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package org.veroscript;

import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * Copied statistics with stable native field names and preserved 64-bit counters.
 * Session execution statistics describe the most recent execution; cache
 * statistics describe the session cache. The {@code *_entries} fields count
 * compilation plans, while {@code *_executions} count actual executable entries,
 * including entries that exit with an error or control transfer. Direct calls
 * and typed loops are nested events and must not be added as separate calls.
 */
public final class JitStatistics {
	private static final String[] FIELDS = {"compile_attempts", "cache_hits", "compiled_entries", "native_leaf_entries", "native_cfg_entries", "bridge_trampoline_entries", "linear_trampoline_entries", "vm_trampoline_entries", "unsupported_entries", "dispatch_attempts", "dispatches", "fallbacks", "failures", "cache_invalidations", "hotness_deferrals", "hot_functions", "compile_budget_skips", "cache_capacity_skips", "eager_compile_skips", "array_fast_path_pushes", "array_fast_path_gets", "array_fast_path_sets", "scalar_map_fast_path_gets", "scalar_map_fast_path_sets", "scalar_method_fast_path_i32", "scalar_method_fast_path_u32", "scalar_method_fast_path_f64", "scalar_function_fast_path_i32", "scalar_function_fast_path_u32", "scalar_function_fast_path_f64", "scalar_native_fast_path_calls", "inlined_call_sites", "linear_frame_reuses", "linear_scratch_reuses", "linear_scratch_allocations", "linear_argument_scratch_leases", "linear_argument_scratch_reuses", "scalar_method_fast_path_mixed", "scalar_function_fast_path_mixed", "direct_native_calls", "cost_model_vm_fallbacks", "native_typed_loop_executions", "controlled_native_executions", "aot_executions", "native_leaf_executions", "native_cfg_executions", "bridge_executions", "linear_executions", "vm_trampoline_executions"};
	private static final String[] CACHE = {"compile_attempts", "retained_payload_bytes", "native_bytes", "resource_limit_reached"};
	private final Map<String, Long> values;

	JitStatistics(long[] data, boolean cache) {
		String[] names = cache ? CACHE : FIELDS;
		if (data.length != names.length) throw new IllegalStateException("JNI statistics layout mismatch");
		Map<String, Long> copy = new LinkedHashMap<>();
		for (int i = 0; i < names.length; ++i) copy.put(names[i], data[i]);
		values = Collections.unmodifiableMap(copy);
	}
	public Map<String, Long> values() { return values; }
	public long get(String field) {
		Long value = values.get(field);
		if (value == null) throw new IllegalArgumentException("Unknown statistic: " + field);
		return value;
	}
}

