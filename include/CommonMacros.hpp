#pragma once
#include "glad/glad.h"
#include <iostream>


// portable "stop in the debugger" (__debugbreak only exists on Windows compilers)
#if defined(_WIN32)
	#define MIRT_DEBUGBREAK() __debugbreak()
#elif defined(__clang__)
	#define MIRT_DEBUGBREAK() __builtin_debugtrap()
#else
	#include <csignal>
	#define MIRT_DEBUGBREAK() std::raise(SIGTRAP)
#endif

#define ASSERT(x)                                                                                                             \
	if(!(x)) MIRT_DEBUGBREAK();

#define GLCALL(x)                                                                                                             \
	GLCLEARERROR();                                                                                                           \
	x;                                                                                                                        \
	ASSERT(GLLOGCALL(#x, __FILE__, __LINE__))

static void GLCLEARERROR() { while(glGetError() != GL_NO_ERROR); }
static bool GLLOGCALL(const char* function, const char* file, int line) {
	while(GLenum error = glGetError()) {
		std::cout << "[OpenGL Error] (" << error << "): " << function << " " << file << ":" << line << std::endl;

		return false;
	}
	return true;
}