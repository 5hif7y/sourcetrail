#ifndef UTILITY_CXX_PATH_DETECTION_H
#define UTILITY_CXX_PATH_DETECTION_H

#include "CombinedPathDetector.h"

// Detectors of the system header and framework search paths of C/C++. Empty
// without the C/C++ language package (BUILD_CXX_LANGUAGE_PACKAGE).
namespace utility
{
std::shared_ptr<CombinedPathDetector> getCxxVsHeaderPathDetector();
std::shared_ptr<CombinedPathDetector> getCxxHeaderPathDetector();
std::shared_ptr<CombinedPathDetector> getCxxFrameworkPathDetector();
}	 // namespace utility

#endif	  // UTILITY_CXX_PATH_DETECTION_H
