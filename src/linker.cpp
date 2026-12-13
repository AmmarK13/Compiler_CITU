// Citu v2.0 Object Generator & Linker (Stage 7)
// Compiles output/target.c into an ELF object file (output/program.o) and
// links it with the C runtime library into a native executable (output/program).

#include "citu_common.h"

#include <cstdlib>

namespace citu {

class Linker : public CompilerStage {
public:
    Linker() : CompilerStage("Linker") {}

    bool run(const string& cPath   = "output/target.c",
             const string& objPath = "output/program.o",
             const string& exePath = "output/program");

private:
    static string shellQuote(const string& path);
};

string Linker::shellQuote(const string& path) {
    string quoted = "'";
    for (char c : path) {
        if (c == '\'') quoted += "'\\''";
        else quoted += c;
    }
    quoted += "'";
    return quoted;
}

bool Linker::run(const string& cPath, const string& objPath, const string& exePath) {
    resetErrors();

    if (!filesystem::exists(cPath)) {
        reportError(0, "could not find '" + cPath + "' (run target_codegen first)");
        FileIO::removeIfExists(objPath);
        return failAndClean(exePath);
    }

    FileIO::ensureParentDir(objPath);
    FileIO::ensureParentDir(exePath);

    // Step 1: Compile C target into relocatable object file (.o)
    string compileCmd = "gcc -std=c11 -O0 -c " + shellQuote(cPath) + " -o " + shellQuote(objPath);
    cout << "[Assemble/Compile] " << compileCmd << "\n";
    if (system(compileCmd.c_str()) != 0) {
        reportError(0, "failed to compile '" + cPath + "' to object file '" + objPath + "'");
        FileIO::removeIfExists(objPath);
        return failAndClean(exePath, "Linking failed. " + exePath + " was not generated.");
    }

    // Step 2: Link object file with libc/libm into native executable
    string linkCmd = "gcc " + shellQuote(objPath) + " -o " + shellQuote(exePath) + " -lm";
    cout << "[Link]             " << linkCmd << "\n";
    if (system(linkCmd.c_str()) != 0) {
        reportError(0, "failed to link '" + objPath + "' into executable '" + exePath + "'");
        return failAndClean(exePath, "Linking failed. " + exePath + " was not generated.");
    }

    cout << "\nExecutable built successfully:\n";
    cout << "  Object file: " << objPath << "\n";
    cout << "  Executable:  " << exePath << "\n";
    return true;
}

} // namespace citu

int main(int argc, char* argv[]) {
    string cPath   = (argc >= 2) ? argv[1] : "output/target.c";
    string objPath = (argc >= 3) ? argv[2] : "output/program.o";
    string exePath = (argc >= 4) ? argv[3] : "output/program";

    citu::Linker linker;
    return linker.run(cPath, objPath, exePath) ? 0 : 1;
}