/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of wxAppCreator (private source; see LICENSE.md).
 */

#include "Resolver.h"

#include <algorithm>
#include <map>
#include <set>

namespace Engine {

	namespace {

		enum class VisitState { Unvisited, Visiting, Visited };

		bool topoSortModules(const Catalog& cat, const std::set<std::string>& active,
			std::vector<std::string>& order, std::vector<std::string>& errors) {
			std::map<std::string, VisitState> state;
			auto visit = [&](auto& self, const std::string& id) -> bool {
				const VisitState st = state[id];
				if (st == VisitState::Visited) return true;
				if (st == VisitState::Visiting) {
					errors.push_back("cyclic module dependency involving '" + id + "'");
					return false;
				}
				state[id] = VisitState::Visiting;
				const Module* mod = cat.module(id);
				if (mod) {
					for (const auto& dep : mod->deps) {
						if (active.count(dep) && !self(self, dep)) return false;
					}
				}
				state[id] = VisitState::Visited;
				order.push_back(id);
				return true;
			};
			for (const auto& id : active) {
				if (!visit(visit, id)) return false;
			}
			return true;
		}

		bool topoSortLibraries(const Catalog& cat, const std::set<std::string>& active,
			std::vector<std::string>& order, std::vector<std::string>& errors) {
			std::map<std::string, VisitState> state;
			auto visit = [&](auto& self, const std::string& id) -> bool {
				const VisitState st = state[id];
				if (st == VisitState::Visited) return true;
				if (st == VisitState::Visiting) {
					errors.push_back("cyclic library dependency involving '" + id + "'");
					return false;
				}
				state[id] = VisitState::Visiting;
				const Library* lib = cat.library(id);
				if (lib) {
					for (const auto& dep : lib->deps) {
						if (active.count(dep) && !self(self, dep)) return false;
					}
				}
				state[id] = VisitState::Visited;
				order.push_back(id);
				return true;
			};
			for (const auto& id : active) {
				if (!visit(visit, id)) return false;
			}
			return true;
		}

	} // namespace

	bool Resolution::licenseBlocked() const {
		for (const auto& issue : licenses) {
			if (issue.level == LicenseIssue::Level::Error) return true;
		}
		return false;
	}

	Resolution Resolve(const Catalog& catalog, const ResolveRequest& req) {
		Resolution res;
		std::set<std::string> requested;
		std::set<std::string> active;
		std::vector<std::string> queue;

		for (const auto& id : req.modules) {
			if (!catalog.module(id)) {
				res.errors.push_back("unknown module '" + id + "'");
				continue;
			}
			requested.insert(id);
			if (active.insert(id).second) queue.push_back(id);
		}
		for (const auto& [id, mod] : catalog.modules) {
			if (mod.required && active.insert(id).second) {
				queue.push_back(id);
				if (!requested.count(id)) res.added.push_back(id);
			}
		}

		// Transitive closure of module requirements.
		for (size_t i = 0; i < queue.size(); ++i) {
			const Module* mod = catalog.module(queue[i]);
			if (!mod) continue;
			for (const auto& dep : mod->deps) {
				if (!catalog.module(dep)) {
					res.errors.push_back("module '" + mod->id + "' requires unknown module '" + dep + "'");
					continue;
				}
				if (active.insert(dep).second) {
					queue.push_back(dep);
					if (!requested.count(dep)) res.added.push_back(dep);
				}
			}
		}

		// Conflict and exclusive-group checks.
		std::map<std::string, std::string> groupOwner;
		for (const auto& id : active) {
			const Module* mod = catalog.module(id);
			if (!mod) continue;
			for (const auto& conf : mod->conflicts) {
				if (active.count(conf) && id < conf) {
					res.errors.push_back("modules '" + id + "' and '" + conf + "' conflict");
				}
			}
			if (!mod->group.empty()) {
				auto [it, inserted] = groupOwner.emplace(mod->group, id);
				if (!inserted) {
					res.errors.push_back("modules '" + it->second + "' and '" + id +
						"' both belong to exclusive group '" + mod->group + "'");
				}
			}
		}

		std::sort(res.added.begin(), res.added.end());
		topoSortModules(catalog, active, res.modules, res.errors);

		// Collect libraries (transitive closure) and defines/systemLibs.
		std::set<std::string> activeLibs;
		std::vector<std::string> libQueue;
		for (const auto& id : res.modules) {
			const Module* mod = catalog.module(id);
			if (!mod) continue;
			for (const auto& def : mod->defines) res.defines.insert(def);
			for (const auto& sl : mod->systemLibs) res.systemLibs.insert(sl);
			for (const auto& libId : mod->libraries) {
				if (!catalog.library(libId)) {
					res.errors.push_back("module '" + id + "' needs unknown library '" + libId + "'");
					continue;
				}
				if (activeLibs.insert(libId).second) libQueue.push_back(libId);
			}
		}
		for (size_t i = 0; i < libQueue.size(); ++i) {
			const Library* lib = catalog.library(libQueue[i]);
			if (!lib) continue;
			for (const auto& sl : lib->systemLibs) res.systemLibs.insert(sl);
			for (const auto& dep : lib->deps) {
				if (!catalog.library(dep)) {
					res.errors.push_back("library '" + lib->id + "' requires unknown library '" + dep + "'");
					continue;
				}
				if (activeLibs.insert(dep).second) libQueue.push_back(dep);
			}
		}

		topoSortLibraries(catalog, activeLibs, res.libraries, res.errors);

		for (const auto& libId : res.libraries) {
			const Library* lib = catalog.library(libId);
			if (!lib) continue;
			auto issues = CheckLicense(req.appLicense, libId, lib->license, req.staticLink);
			res.licenses.insert(res.licenses.end(), issues.begin(), issues.end());
		}

		return res;
	}

	std::vector<std::string> DefaultSelection(const Catalog& catalog) {
		std::vector<std::string> out;
		for (const auto& [id, mod] : catalog.modules) {
			if (mod.selectedByDefault || mod.required) out.push_back(id);
		}
		return out;
	}

}
