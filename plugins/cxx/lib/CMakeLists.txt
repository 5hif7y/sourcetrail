# The C++ plugin is a DLL loaded from app/plugins, except with SOURCETRAIL_STATIC_CRT:
# then it is linked into sourcetrail_cli and sourcetrail_indexer, which register it
# directly (registerCxxPluginStatic), so no CRT object crosses a module boundary.
if(SOURCETRAIL_STATIC_CRT)
	set(sourcetrailCxxPluginType STATIC)
else()
	set(sourcetrailCxxPluginType SHARED)
endif()

add_library(Sourcetrail_lib_cxx ${sourcetrailCxxPluginType}
	CxxPluginStatic.h
	PluginInit.cpp
	DebugStubs.cpp
	data/indexer/CxxIndexerCommandProvider.cpp
	data/indexer/CxxIndexerCommandProvider.h
	data/indexer/IndexerCommandCxx.cpp
	data/indexer/IndexerCommandCxx.h
	data/indexer/IndexerCxx.cpp
	data/indexer/IndexerCxx.h

	data/parser/cxx/name/CxxDeclName.cpp
	data/parser/cxx/name/CxxDeclName.h
	data/parser/cxx/name/CxxFunctionDeclName.cpp
	data/parser/cxx/name/CxxFunctionDeclName.h
	data/parser/cxx/name/CxxName.cpp
	data/parser/cxx/name/CxxName.h
	data/parser/cxx/name/CxxQualifierFlags.cpp
	data/parser/cxx/name/CxxQualifierFlags.h
	data/parser/cxx/name/CxxStaticFunctionDeclName.cpp
	data/parser/cxx/name/CxxStaticFunctionDeclName.h
	data/parser/cxx/name/CxxTypeName.cpp
	data/parser/cxx/name/CxxTypeName.h
	data/parser/cxx/name/CxxVariableDeclName.cpp
	data/parser/cxx/name/CxxVariableDeclName.h

	data/parser/cxx/name_resolver/CxxDeclNameResolver.cpp
	data/parser/cxx/name_resolver/CxxDeclNameResolver.h
	data/parser/cxx/name_resolver/CxxNameResolver.cpp
	data/parser/cxx/name_resolver/CxxNameResolver.h
	data/parser/cxx/name_resolver/CxxSpecifierNameResolver.cpp
	data/parser/cxx/name_resolver/CxxSpecifierNameResolver.h
	data/parser/cxx/name_resolver/CxxTemplateArgumentNameResolver.cpp
	data/parser/cxx/name_resolver/CxxTemplateArgumentNameResolver.h
	data/parser/cxx/name_resolver/CxxTemplateParameterStringResolver.cpp
	data/parser/cxx/name_resolver/CxxTemplateParameterStringResolver.h
	data/parser/cxx/name_resolver/CxxTypeNameResolver.cpp
	data/parser/cxx/name_resolver/CxxTypeNameResolver.h

	data/parser/cxx/ASTAction.cpp
	data/parser/cxx/ASTAction.h
	data/parser/cxx/ASTConsumer.cpp
	data/parser/cxx/ASTConsumer.h
	data/parser/cxx/CanonicalFilePathCache.cpp
	data/parser/cxx/CanonicalFilePathCache.h
	data/parser/cxx/CommentHandler.cpp
	data/parser/cxx/CommentHandler.h
	data/parser/cxx/ClangInvocationInfo.cpp
	data/parser/cxx/ClangInvocationInfo.h
	data/parser/cxx/CxxAstVisitor.cpp
	data/parser/cxx/CxxAstVisitor.h
	data/parser/cxx/CxxAstVisitorComponent.cpp
	data/parser/cxx/CxxAstVisitorComponent.h
	data/parser/cxx/CxxAstVisitorComponentBraceRecorder.cpp
	data/parser/cxx/CxxAstVisitorComponentBraceRecorder.h
	data/parser/cxx/CxxAstVisitorComponentContext.cpp
	data/parser/cxx/CxxAstVisitorComponentContext.h
	data/parser/cxx/CxxAstVisitorComponentDeclRefKind.cpp
	data/parser/cxx/CxxAstVisitorComponentDeclRefKind.h
	data/parser/cxx/CxxAstVisitorComponentImplicitCode.cpp
	data/parser/cxx/CxxAstVisitorComponentImplicitCode.h
	data/parser/cxx/CxxAstVisitorComponentIndexer.cpp
	data/parser/cxx/CxxAstVisitorComponentIndexer.h
	data/parser/cxx/CxxAstVisitorComponentTypeRefKind.cpp
	data/parser/cxx/CxxAstVisitorComponentTypeRefKind.h
	data/parser/cxx/CxxCompilationDatabaseSingle.cpp
	data/parser/cxx/CxxCompilationDatabaseSingle.h
	data/parser/cxx/CxxContext.cpp
	data/parser/cxx/CxxContext.h
	data/parser/cxx/CxxDiagnosticConsumer.cpp
	data/parser/cxx/CxxDiagnosticConsumer.h
	data/parser/cxx/CxxParser.cpp
	data/parser/cxx/CxxParser.h
	data/parser/cxx/CxxVerboseAstVisitor.cpp
	data/parser/cxx/CxxVerboseAstVisitor.h
	data/parser/cxx/GeneratePCHAction.cpp
	data/parser/cxx/GeneratePCHAction.h
	data/parser/cxx/PreprocessorCallbacks.cpp
	data/parser/cxx/PreprocessorCallbacks.h
	data/parser/cxx/SingleFrontendActionFactory.cpp
	data/parser/cxx/SingleFrontendActionFactory.h
	data/parser/cxx/utilityClang.cpp
	data/parser/cxx/utilityClang.h

	project/SourceGroupCxxCdb.cpp
	project/SourceGroupCxxCdb.h
	project/SourceGroupCxxCodeblocks.cpp
	project/SourceGroupCxxCodeblocks.h
	project/SourceGroupCxxEmpty.cpp
	project/SourceGroupCxxEmpty.h
	project/SourceGroupFactoryModuleCxx.cpp
	project/SourceGroupFactoryModuleCxx.h
	project/utilitySourceGroupCxx.cpp
	project/utilitySourceGroupCxx.h

	utility/codeblocks/CodeblocksCompiler.cpp
	utility/codeblocks/CodeblocksCompiler.h
	utility/codeblocks/CodeblocksCompilerVarType.cpp
	utility/codeblocks/CodeblocksCompilerVarType.h
	utility/codeblocks/CodeblocksProject.cpp
	utility/codeblocks/CodeblocksProject.h
	utility/codeblocks/CodeblocksTarget.cpp
	utility/codeblocks/CodeblocksTarget.h
	utility/codeblocks/CodeblocksTargetRelationType.cpp
	utility/codeblocks/CodeblocksTargetRelationType.h
	utility/codeblocks/CodeblocksUnit.cpp
	utility/codeblocks/CodeblocksUnit.h

	utility/CompilationDatabase.cpp
	utility/CompilationDatabase.h
	utility/IncludeDirective.cpp
	utility/IncludeDirective.h
	utility/IncludeProcessing.cpp
	utility/IncludeProcessing.h

	LanguagePackageCxx.cpp
	LanguagePackageCxx.h
)
setDefaultTargetOptions(Sourcetrail_lib_cxx)

# Unity build is NOT enabled here: our CommentHandler, ASTConsumer and
# GeneratePCHAction collide with the clang:: symbols of the same name, and
# DebugStubs.cpp cannot be combined with the PCH. Tested at batch size 8; the
# potential gain (~15 s) does not justify qualifying every symbol.

# Precompile the Clang/LLVM headers that most translation units pull in. These
# headers dominate the per-file cost of this plugin, so a PCH pays off even
# though it is large. Template-heavy headers used by only a few files (e.g.
# RecursiveASTVisitor.h) are intentionally left out.
target_precompile_headers(Sourcetrail_lib_cxx
	PRIVATE
		<clang/AST/ASTContext.h>
		<clang/AST/Decl.h>
		<clang/AST/DeclCXX.h>
		<clang/AST/DeclTemplate.h>
		<clang/Basic/SourceManager.h>
		<clang/Frontend/CompilerInstance.h>
		<clang/Lex/Preprocessor.h>
		<clang/Tooling/CompilationDatabase.h>
		<clang/Tooling/Tooling.h>
		<llvm/Support/raw_ostream.h>
		<string>
		<vector>
		<map>
		<set>
		<memory>
		<sstream>
		<unordered_map>
)

# DebugStubs.cpp defines the debug CRT symbols it stubs itself and conflicts
# with the standard headers pulled in by the PCH, so it is compiled without it.
set_source_files_properties(DebugStubs.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

target_include_directories(Sourcetrail_lib_cxx
	PUBLIC
		data/indexer
		data/parser/cxx/name
		data/parser/cxx/name_resolver
		data/parser/cxx
		project
		utility/codeblocks
		utility/
		.
)

target_link_libraries(Sourcetrail_lib_cxx
	PUBLIC
		Sourcetrail_lib
		sourcetrail_plugin_cxx
		External_lib_clang
)

# C++20, not the project's C++23: in C++23 std::unique_ptr is constexpr, and MSVC
# 14.52 then instantiates its destructor where Clang's Diagnostic.h holds a
# unique_ptr of the still incomplete DiagnosticConsumer (C2027 in the precompiled
# header). LLVM itself is built as C++17, and this plugin uses nothing of C++23.
set_target_properties(Sourcetrail_lib_cxx PROPERTIES
	OUTPUT_NAME "sourcetrail_cxx_plugin"
	CXX_STANDARD 20
)
# <build>/<config>/app with multi-config generators, <build>/app with Ninja or
# Makefiles: next to the executables, which load it from app/plugins.
setAppOutputDirectory(Sourcetrail_lib_cxx)

if(SOURCETRAIL_STATIC_CRT)
	target_compile_definitions(Sourcetrail_lib_cxx PUBLIC SOURCETRAIL_CXX_PLUGIN_STATIC=1)
else()
	add_custom_command(TARGET Sourcetrail_lib_cxx POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
		$<TARGET_FILE:Sourcetrail_lib_cxx>
		$<TARGET_FILE_DIR:Sourcetrail_lib_cxx>/plugins/$<TARGET_FILE_NAME:Sourcetrail_lib_cxx>
	)
endif()
