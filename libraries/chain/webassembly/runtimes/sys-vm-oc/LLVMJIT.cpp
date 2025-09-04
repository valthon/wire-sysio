/*
The SYS VM Optimized Compiler was created in part based on WAVM
https://github.com/WebAssembly/wasm-jit-prototype
subject the following:

Copyright (c) 2016-2019, Andrew Scheidecker
All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
* Redistributions in source code must retain the above copyright notice, this list of conditions and the following disclaimer.
* Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
* Neither the name of WAVM nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL <COPYRIGHT HOLDER> BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include "LLVMJIT.h"
#include "LLVMEmitIR.h"

#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/DynamicLibrary.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Verifier.h"
#include "llvm/ExecutionEngine/Orc/LLJIT.h"
#include <memory>

namespace sysio { namespace chain { namespace sysvmoc {
namespace LLVMJIT {

std::string getExternalFunctionNameFromIndex(unsigned i) {
    return "wasmFunc" + std::to_string(i+1);
}

instantiated_code instantiateModule(const IR::Module& module, uint64_t stack_size_limit, size_t generated_code_size_limit) {
    static bool inited = false;
    if (!inited) {
        inited = true;
        llvm::InitializeNativeTarget();
        llvm::InitializeNativeTargetAsmPrinter();
        llvm::InitializeNativeTargetAsmParser();
        llvm::sys::DynamicLibrary::LoadLibraryPermanently(nullptr);
    }

    // Emit LLVM IR for the module.
    auto llvmModule = emitModule(module);

    // Verify the module.
    std::string verifyOutputString;
    llvm::raw_string_ostream verifyOutputStream(verifyOutputString);
    if (llvm::verifyModule(*llvmModule, &verifyOutputStream)) {
        // Handle verification error (could throw or exit)
        abort();
    }

    // Create LLJIT instance
    auto jitExpected = llvm::orc::LLJITBuilder().create();
    if (!jitExpected) {
        abort();
    }
    auto jit = std::move(jitExpected.get());

    // Add module to JIT
    auto threadSafeModule = llvm::orc::ThreadSafeModule(std::unique_ptr<llvm::Module>(llvmModule), std::make_unique<llvm::LLVMContext>());
    if (auto err = jit->addIRModule(std::move(threadSafeModule))) {
        abort();
    }

    instantiated_code ret;
    // Function offsets: map function index to address
    for (unsigned i = 0; i < module.functions.defs.size(); ++i) {
        std::string funcName = getExternalFunctionNameFromIndex(i); // You may need to implement this helper
        auto sym = jit->lookup(funcName);
        if (!sym) {
            abort();
        }
        ret.function_offsets[i] = sym->getAddress();
    }
    // Table offset: if needed, lookup table symbol
    ret.table_offset = 0; // Set to 0 or lookup if required

    // Code: not directly available, but can be left empty or filled if needed
    ret.code.clear();

    return ret;
}

} // namespace LLVMJIT
}}}
