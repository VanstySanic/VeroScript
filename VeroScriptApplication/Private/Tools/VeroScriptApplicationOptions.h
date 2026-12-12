// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptLocale.h"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace VeroScript::Application::Detail
{
	inline std::string BackendOptionService(std::string_view Name,
		const std::map<std::string, std::string>& Aliases)
	{
		if (Name.rfind("--", 0) != 0) return {};
		Name.remove_prefix(2);
		if (const auto Found = Aliases.find(std::string(Name)); Found != Aliases.end())
			return Found->second;
		constexpr std::string_view Suffix = "-backend";
		if (Name.size() <= Suffix.size() || Name.substr(Name.size() - Suffix.size()) != Suffix) return {};
		Name.remove_suffix(Suffix.size());
		if (Name.size() < 2 || Name.size() > 64 || Name.front() == '-' || Name.back() == '-' ||
		    Name.find("--") != Name.npos || !std::all_of(Name.begin(), Name.end(), [](char C)
		{
			return (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9') || C == '-';
		}))
			return {};
		return std::string(Name);
	}

	inline bool ApplicationValueOption(std::string_view Name)
	{
		return Name == "--application-file" || Name == "--application-expected-identity" ||
		    Name == "--crypto-library" || Name == "--keyring" ||
		    Name == "--runtime" || Name == "--path" || Name == "--application-cache" ||
		    Name == "--application-data-root" || Name == "--export-dependencies" || Name == "--stdlib-path";
	}

	inline bool ApplicationFlagOption(std::string_view Name)
	{
		return Name == "--check" || Name == "--require-signature" || Name == "--application-delegated" ||
		    Name == "--offline" || Name == "--no-install";
	}

	struct FApplicationHostOption
	{
		std::string_view Name, Value;
		std::string Service;
	};

	struct FApplicationArguments
	{
		std::vector<FApplicationHostOption> Host;
		std::string_view File;
		std::size_t ScriptStart = 0;
		bool UnresolvedAlias = false;
		bool UsedAlias = false;
		std::string Error;

		std::string_view Get(std::string_view Name) const
		{
			const auto Found = std::find_if(Host.rbegin(), Host.rend(), [&](const auto& Option)
			{
				return Option.Name == Name;
			});
			return Found == Host.rend() ? std::string_view{} : Found->Value;
		}
	};

	inline FApplicationArguments ScanApplicationArguments(const std::vector<std::string>& Args, bool Bootstrap,
	    const std::map<std::string, std::string>& Aliases = {}, bool Probe = false)
	{
		FApplicationArguments Result;
		Result.ScriptStart = Args.size();
		for (std::size_t I = 1; I < Args.size(); ++I)
		{
			const std::string_view Token(Args[I]);
			if (Token == "--")
			{
				Result.ScriptStart = I + 1;
				break;
			}
			if (ApplicationFlagOption(Token))
			{
				Result.Host.push_back({Token, Token, {}});
				continue;
			}
			const auto Equal = Token.find('=');
			const auto Name = Token.substr(0, Equal);
			auto Service = BackendOptionService(Name, Aliases);
			const bool Known = !Service.empty() || ApplicationValueOption(Name);
			if (Aliases.empty() && !Service.empty() && Service != "vm" && Service != "jit")
				Result.UnresolvedAlias = true;
			if (!Known)
			{
				const bool Option = Token.size() > 1 && Token.front() == '-';
				if (!Bootstrap && Result.File.empty() && !Option)
				{
					Result.File = Token;
					continue;
				}
				// The trial may advance only across a plausible value-taking alias.
				// The authoritative scan stops at the first unknown option or script argument.
				const bool PossibleAlias = Name.size() >= 4 && Name.size() <= 66 &&
				    Name.rfind("--", 0) == 0 && Name[2] != '-' && Name.back() != '-' &&
				    Name.substr(2).find("--") == Name.npos &&
				    std::all_of(Name.begin() + 2, Name.end(), [](char C)
				    {
					    return (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9') || C == '-';
				    });
				Result.UnresolvedAlias |= PossibleAlias;
				if (!Probe || !PossibleAlias)
				{
					Result.ScriptStart = I;
					if (!Bootstrap && Result.File.empty())
						Result.Error = Locale::FormatDiagnosticMessage(
						    "app.unknown_option", {std::string(Token)}, "unknown application option: {0}");
					break;
				}
			}
			Result.UsedAlias |= !Service.empty() && BackendOptionService(Name, {}) != Service;
			const auto Value = Equal != Token.npos ? Token.substr(Equal + 1) :
			    I + 1 < Args.size() && Args[I + 1].rfind("--", 0) != 0
			        ? std::string_view(Args[I + 1]) : std::string_view{};
			if (Value.empty())
			{
				Result.ScriptStart = I;
				Result.Error = Locale::FormatDiagnosticMessage(
				    "app.missing_option_value", {std::string(Name)}, "missing value for {0}");
				break;
			}
			if (Equal == Token.npos) ++I;
			if (!Known) continue;
			Result.Host.push_back({Name, Value, std::move(Service)});
			if (Name == "--application-file") Result.File = Value;
		}
		return Result;
	}
}
