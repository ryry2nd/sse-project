#include "HeadJITUnusable.hpp"

using namespace Engine::Scripting::Internal;

#ifdef DISABLE_LLVM
bool Unusable::initModuleJITMax(const char* path, void *& runtimeMax) {return false;}
void Unusable::removeJITMax(void *& runtimeMax) {}
void *Unusable::getFunctionJITMax(const char *funcname, void *& runtimeMax) {return nullptr;}
#else
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Module.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/TargetSelect.h>

#ifdef DEBUG
#ifndef _WIN32
#include <llvm/ExecutionEngine/Orc/Debugging/DebuggerSupport.h>
#include <llvm/ExecutionEngine/Orc/TargetProcess/JITLoaderGDB.h>
#include <llvm/ExecutionEngine/Orc/TargetProcess/RegisterEHFrames.h>
#include <llvm/Support/Compiler.h>
#include <llvm/Support/raw_ostream.h>

LLVM_ATTRIBUTE_USED void linkOrcDebugComponents() {
    llvm::errs() << (void *)&llvm_orc_registerEHFrameSectionWrapper
                 << (void *)&llvm_orc_deregisterEHFrameSectionWrapper
                 << (void *)&llvm_orc_registerJITLoaderGDBWrapper
                 << (void *)&llvm_orc_registerJITLoaderGDBAllocAction;
}
#endif
#endif

using namespace llvm;
using namespace llvm::orc;

struct HostExport {
	void *addr;
	bool isFunction;
};

static std::map<std::string, HostExport> g_hostExports;
static std::mutex g_hostExportsMutex;

class HostExportsGenerator : public DefinitionGenerator {
public:
	Error tryToGenerate(LookupState &, LookupKind, JITDylib &JD,
						JITDylibLookupFlags,
						const SymbolLookupSet &Names) override {
		SymbolMap found;
		{
			std::lock_guard<std::mutex> lk(g_hostExportsMutex);
			for (auto &KV : Names) {
				const SymbolStringPtr &name = KV.first;
				auto it = g_hostExports.find((*name).str());
				if (it == g_hostExports.end())
					continue;

				JITSymbolFlags flags = JITSymbolFlags::Exported;
				if (it->second.isFunction)
					flags |= JITSymbolFlags::Callable;

				found[name] = {ExecutorAddr::fromPtr(it->second.addr), flags};
			}
		}

		if (found.empty())
			return Error::success();

		return JD.define(absoluteSymbols(std::move(found)));
	}
};

class LLVMRuntime {
public:
	LLVMRuntime() {
		InitializeNativeTarget();
		InitializeNativeTargetAsmPrinter();
		InitializeNativeTargetAsmParser();

		auto jtmbOrErr = JITTargetMachineBuilder::detectHost();
		if (!jtmbOrErr) {
			logAllUnhandledErrors(jtmbOrErr.takeError(), errs(), "[JIT] detectHost failed: ");
			return;
		}
		auto jtmb = std::move(*jtmbOrErr);
		jtmb.setRelocationModel(Reloc::PIC_);
		jtmb.setCodeModel(CodeModel::Small);

		LLJITBuilder builder;
		builder.setJITTargetMachineBuilder(std::move(jtmb));

	#ifdef DEBUG
	#ifndef _WIN32
		builder.setPrePlatformSetup([](LLJIT &jit) -> Error {
			if (auto err = enableDebuggerSupport(jit)) {
				logAllUnhandledErrors(
					std::move(err), errs(), "[JIT] Debugger support: ");
			}
			return Error::success();
		});
	#endif
	#endif

		auto jitOrErr = builder.create();

		if (!jitOrErr) {
			logAllUnhandledErrors(
				jitOrErr.takeError(), errs(),
				"[JIT] create failed: "
			);
			return;
		}

		m_jit = std::move(*jitOrErr);

		auto gen = DynamicLibrarySearchGenerator::GetForCurrentProcess(
			m_jit->getDataLayout().getGlobalPrefix());
		if (!gen) {
			logAllUnhandledErrors(gen.takeError(), errs(), "[JIT] process symbol generator failed: ");
			return;
		}
		m_jit->getMainJITDylib().addGenerator(std::move(*gen));
		m_jit->getMainJITDylib().addGenerator(std::make_unique<HostExportsGenerator>());
	}

	~LLVMRuntime() {
		if (!m_jit)
			return;

		m_initialized = false;
		m_jit.release(); //ToDo make it actually clear the memory
	}

	bool loadModule(const std::string& path) {
		if (!m_jit) {
			errs() << "[JIT] JIT was not created, see earlier error\n";
			return false;
		}

		if (!(path.ends_with(".bc") || path.ends_with(".ll"))) {
			errs() << "[JIT] Unsupported module type: " << path << "\n";
			return false;
		}

		auto context = std::make_unique<LLVMContext>();

		SMDiagnostic err;
		auto module = parseIRFile(path, err, *context);
		if (!module) {
			err.print("[JIT] LLVM Loader", errs());
			return false;
		}

		#ifdef DEBUG
		#ifdef _WIN32
		if (!module->getNamedMetadata("llvm.dbg.cu")) {
			errs() << "[JIT] WARNING: Module contains no debug metadata: "
				<< path << "\n";
		} else {
			errs() << "[JIT] Debug metadata found: "
				<< path << "\n";
		}
		#endif
		#endif

		// Give the module its own __dso_handle so it lands inside the JIT allocation
		if (auto *gv = module->getNamedGlobal("__dso_handle")) {
			if (gv->isDeclaration()) {
				gv->setInitializer(Constant::getNullValue(gv->getValueType()));
				gv->setLinkage(GlobalValue::InternalLinkage);
				gv->setConstant(false);
			}
		}

		std::vector<std::pair<std::string, bool>> exported;

		for (auto &f : *module) {
			if (f.isDeclaration())
				continue;
			m_defined.insert(f.getName().str());
			if (!f.hasLocalLinkage() && !f.hasLinkOnceLinkage() && !f.isIntrinsic())
				exported.emplace_back(f.getName().str(), true);
		}

		for (auto &g : module->globals()) {
			if (g.isDeclaration())
				continue;
			if (!g.hasLocalLinkage() && !g.hasLinkOnceLinkage() &&
				!g.getName().starts_with("llvm."))
				exported.emplace_back(g.getName().str(), false);
		}

		ThreadSafeModule tsm(std::move(module), std::move(context));

		if (auto e = m_jit->addIRModule(std::move(tsm))) {
			logAllUnhandledErrors(std::move(e), errs(), "[JIT] addIRModule failed: ");
			return false;
		}

		if (auto e = m_jit->initialize(m_jit->getMainJITDylib())) {
			logAllUnhandledErrors(std::move(e), errs(), "[JIT] initialize (global constructors) failed: ");
			return false;
		}

		std::vector<std::pair<std::string, HostExport>> resolved;

		for (auto &[name, isFunction] : exported) {
			auto sym = m_jit->lookup(name);
			if (!sym) {
				consumeError(sym.takeError());
				continue;
			}
			std::string mangled = (*m_jit->mangleAndIntern(name)).str();
			resolved.push_back({mangled, {sym->toPtr<void *>(), isFunction}});
		}

		{
			std::lock_guard<std::mutex> lk(g_hostExportsMutex);
			for (auto &[mangled, exp] : resolved)
				g_hostExports[mangled] = exp;
		}

		m_initialized = true;

		return true;
	}

	void *getFunction(const std::string& name) {
		if (!m_jit || !m_defined.contains(name))
			return nullptr;
		auto symbol = m_jit->lookup(name);
		if (!symbol) {
			logAllUnhandledErrors(symbol.takeError(), errs());
			return nullptr;
		}
		return symbol->toPtr<void *>();
	}

private:
	std::unique_ptr<LLJIT> m_jit;
	std::set<std::string> m_defined;
	llvm::orc::LocalCXXRuntimeOverrides m_cxxRuntimeOverrides;
	bool m_initialized = false;
};

bool Unusable::initModuleJITMax(const char* path, void *& runtimeMax) {
	auto runtime = new LLVMRuntime();

	runtimeMax = reinterpret_cast<void *>(runtime);

	return runtime->loadModule(path);
}

void Unusable::removeJITMax(void *& runtimeMax) {
	if (runtimeMax) {
		delete reinterpret_cast<LLVMRuntime *>(runtimeMax);
		runtimeMax = nullptr;
	}
}

void *Unusable::getFunctionJITMax(const char *funcname, void *& runtimeMax) {
	if (runtimeMax)
		return reinterpret_cast<LLVMRuntime *>(runtimeMax)->getFunction(funcname);
	return nullptr;
}
#endif
