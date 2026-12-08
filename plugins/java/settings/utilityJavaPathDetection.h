#ifndef UTILITY_JAVA_PATH_DETECTION_H
#define UTILITY_JAVA_PATH_DETECTION_H

#include "CombinedPathDetector.h"

// Detectors of the Java runtime, the JRE system libraries and Maven. Empty
// without the Java language package (BUILD_JAVA_LANGUAGE_PACKAGE).
namespace utility
{
std::shared_ptr<CombinedPathDetector> getJavaRuntimePathDetector();
std::shared_ptr<CombinedPathDetector> getJreSystemLibraryPathsDetector();
std::shared_ptr<CombinedPathDetector> getMavenExecutablePathDetector();
}	 // namespace utility

#endif	  // UTILITY_JAVA_PATH_DETECTION_H
