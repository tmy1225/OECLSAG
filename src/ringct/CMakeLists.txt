# Copyright (c) 2016-2022, The Monero Project
#
# All rights reserved.
#
# Redistribution and use in source and binary forms, with or without modification, are
# permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this list of
#    conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice, this list
#    of conditions and the following disclaimer in the documentation and/or other
#    materials provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors may be
#    used to endorse or promote products derived from this software without specific
#    prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY
# EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
# THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
# PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
# INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
# STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
# THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

set(ringct_basic_sources
  rctOps.cpp
  rctTypes.cpp
  rctCryptoOps.c
  multiexp.cc
  bulletproofs.cc
  bulletproofs_plus.cc)

monero_find_all_headers(ringct_basic_private_headers "${CMAKE_CURRENT_SOURCE_DIR}")

monero_private_headers(ringct_basic
  ${crypto_private_headers})
monero_add_library(ringct_basic
  ${ringct_basic_sources}
  ${ringct_basic_private_headers})
target_link_libraries(ringct_basic
  PUBLIC
    common
    cncrypto
  PRIVATE
    ${OPENSSL_LIBRARIES}
    ${EXTRA_LIBRARIES})

set(ringct_sources
  rctSigs.cpp
)

set(ringct_headers)

set(ringct_private_headers
  rctSigs.h
)

monero_private_headers(ringct
  ${crypto_private_headers})
monero_add_library(ringct
  ${ringct_sources}
  ${ringct_headers}
  ${ringct_private_headers})
target_link_libraries(ringct
  PUBLIC
    common
    cncrypto
    cryptonote_basic
    device
    ${ZMQ_LIB} ${NTL_LIB} ${M_LIB} ${GMP_LIB}
  PRIVATE
    ${OPENSSL_LIBRARIES}
    ${EXTRA_LIBRARIES})

# Sign Servers

set(clsag_signsrv_sources
  obfSignSrv.cpp)

set(clsag_signsrv_headers)

monero_find_all_headers(clsag_signsrv_private_headers "${CMAKE_CURRENT_SOURCE_DIR}")

monero_private_headers(clsag_signsrv
  ${clsag_signsrv_private_headers})
monero_add_executable(clsag_signsrv
  ${clsag_signsrv_sources}
  ${clsag_signsrv_headers}
  ${clsag_signsrv_private_headers})
target_link_libraries(clsag_signsrv
  PRIVATE
    rpc_base
    cryptonote_core
    cncrypto
    crypto
    ${EPEE_READLINE}
    version
    ${Boost_CHRONO_LIBRARY}
    ${Boost_PROGRAM_OPTIONS_LIBRARY}
    ${Boost_FILESYSTEM_LIBRARY}
    ${Boost_LOCALE_LIBRARY}
    ${ICU_LIBRARIES}
    ${Boost_THREAD_LIBRARY}
    ${CMAKE_THREAD_LIBS_INIT}
    ${GNU_READLINE_LIBRARY}
    ${EXTRA_LIBRARIES})
set_property(TARGET clsag_signsrv
  PROPERTY
    OUTPUT_NAME "monero-clsag-srv")
install(TARGETS clsag_signsrv DESTINATION bin)


# Obfuscation Servers

set(esignsrv_sources
  obfESignSrv.cpp)

set(esignsrv_headers)

monero_find_all_headers(esignsrv_private_headers "${CMAKE_CURRENT_SOURCE_DIR}")

monero_private_headers(esignsrv
  ${esignsrv_private_headers})
monero_add_executable(esignsrv
  ${esignsrv_sources}
  ${esignsrv_headers}
  ${esignsrv_private_headers})
target_link_libraries(esignsrv
  PRIVATE
    rpc_base
    cryptonote_core
    cncrypto
    crypto
    ${EPEE_READLINE}
    version
    ${Boost_CHRONO_LIBRARY}
    ${Boost_PROGRAM_OPTIONS_LIBRARY}
    ${Boost_FILESYSTEM_LIBRARY}
    ${Boost_LOCALE_LIBRARY}
    ${ICU_LIBRARIES}
    ${Boost_THREAD_LIBRARY}
    ${CMAKE_THREAD_LIBS_INIT}
    ${GNU_READLINE_LIBRARY}
    ${EXTRA_LIBRARIES})
set_property(TARGET esignsrv
  PROPERTY
    OUTPUT_NAME "monero-esign-srv")
install(TARGETS esignsrv DESTINATION bin)

# 
set(esigndecsrv_sources
  obfESignDecSrv.cpp)

set(esigndecsrv_headers)

monero_find_all_headers(esigndecsrv_private_headers "${CMAKE_CURRENT_SOURCE_DIR}")

monero_private_headers(esigndecsrv
  ${esigndecsrv_private_headers})
monero_add_executable(esigndecsrv
  ${esigndecsrv_sources}
  ${esigndecsrv_headers}
  ${esigndecsrv_private_headers})
target_link_libraries(esigndecsrv
  PRIVATE
    rpc_base
    cryptonote_core
    cncrypto
    crypto
    ${EPEE_READLINE}
    version
    ${Boost_CHRONO_LIBRARY}
    ${Boost_PROGRAM_OPTIONS_LIBRARY}
    ${Boost_FILESYSTEM_LIBRARY}
    ${Boost_LOCALE_LIBRARY}
    ${ICU_LIBRARIES}
    ${Boost_THREAD_LIBRARY}
    ${CMAKE_THREAD_LIBS_INIT}
    ${GNU_READLINE_LIBRARY}
    ${EXTRA_LIBRARIES})
set_property(TARGET esigndecsrv
  PROPERTY
    OUTPUT_NAME "monero-esigndec-srv")
install(TARGETS esigndecsrv DESTINATION bin)
