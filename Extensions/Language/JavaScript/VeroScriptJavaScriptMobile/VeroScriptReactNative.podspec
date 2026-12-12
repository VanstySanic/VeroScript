# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

require "json"

package = JSON.parse(File.read(File.join(__dir__, "package.json")))

Pod::Spec.new do |s|
	s.name         = "VeroScriptReactNative"
	s.version      = package["version"]
	s.summary      = package["description"]
	s.homepage     = "https://github.com/VanstySanic/VeroScript"
	s.license      = package["license"]
	s.authors      = "VanstySanic"

	# React Native 0.76+ requires iOS 15.1 minimum deployment target.
	s.platforms    = { :ios => "15.1" }
	s.source       = { :git => "https://github.com/VanstySanic/VeroScript.git", :tag => "v#{s.version}" }

	s.source_files = "cpp/**/*.{h,cpp}", "ios/**/*.{h,m,mm}"
	s.public_header_files = "cpp/**/*.h"
	s.libraries    = "c++"

	interop_sdk_dir = ENV["VEROSCRIPT_MOBILE_SDK_DIR"]
	header_search_paths = ['"$(PODS_TARGET_SRCROOT)/cpp"']
	library_search_paths = []
	other_ldflags = []

	if interop_sdk_dir && !interop_sdk_dir.empty?
		header_search_paths << "\"#{interop_sdk_dir}/include\""
		header_search_paths << "\"#{interop_sdk_dir}/include/VeroScriptInterop\""
		xcframework = File.join(interop_sdk_dir, "VeroScriptInterop.xcframework")
		if File.exist?(xcframework)
			s.vendored_frameworks = xcframework
		else
			library_search_paths << "\"#{interop_sdk_dir}/lib\""
			other_ldflags << "-lVeroScriptInterop"
		end
	end

	xcconfig = {
		"CLANG_CXX_LANGUAGE_STANDARD" => "c++17",
		"GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) VS_INTEROP_STATIC=1",
		"HEADER_SEARCH_PATHS" => "$(inherited) #{header_search_paths.join(' ')}",
	}
	unless library_search_paths.empty?
		xcconfig["LIBRARY_SEARCH_PATHS"] = "$(inherited) #{library_search_paths.join(' ')}"
	end
	unless other_ldflags.empty?
		xcconfig["OTHER_LDFLAGS"] = "$(inherited) #{other_ldflags.join(' ')}"
	end
	s.pod_target_xcconfig = xcconfig

	if respond_to?(:install_modules_dependencies, true)
		install_modules_dependencies(s)
	else
		s.dependency "React-Core"
	end
end
