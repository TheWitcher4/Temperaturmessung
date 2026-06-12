# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard"
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/1"
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard"
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard/tmp"
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard/src/Temperaturmessung.Debug+ITSboard-stamp"
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard/src"
  "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard/src/Temperaturmessung.Debug+ITSboard-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard/src/Temperaturmessung.Debug+ITSboard-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "C:/VSCode/ITS-BRD-VSC/Programs/Temperaturmessung/tmp/Temperaturmessung.Debug+ITSboard/src/Temperaturmessung.Debug+ITSboard-stamp${cfgdir}") # cfgdir has leading slash
endif()
