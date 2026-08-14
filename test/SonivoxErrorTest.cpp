/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <gtest/gtest.h>
#include <libsonivox/eas.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

struct MockFile {
  const uint8_t* data;
  size_t size;
  size_t failAt;  // Fail if offset >= failAt
};

static int mockReadAt(void* handle, void* buffer, int offset, int size) {
  MockFile* file = (MockFile*)handle;

  if (offset < 0 || size < 0) {
    return -1;
  }
  if (size == 0) {
    return 0;
  }

  size_t uOffset = (size_t)offset;
  size_t uSize = (size_t)size;

  if (uOffset >= file->failAt) {
    return -1;  // Simulate read error
  }

  if (uOffset >= file->size) {
    return 0;
  }
  if (uOffset + uSize > file->size) {
    uSize = file->size - uOffset;
  }

  if (uOffset + uSize > file->failAt) {
    uSize = file->failAt - uOffset;
  }

  memcpy(buffer, file->data + uOffset, uSize);
  return (int)uSize;
}

static int mockGetSize(void* handle) {
  MockFile* file = (MockFile*)handle;
  return file->size;
}

TEST(SonivoxErrorTest, ParseHeaderFailNoHang) {
  const char* imelodyData =
      "BEGIN:IMELODY\r\n"
      "VERSION:1.2\r\n"
      "FORMAT:CLASS1.0\r\n"
      "MELODY:a1b1c1\r\n"
      "END:IMELODY\r\n";

  MockFile mockFile;
  mockFile.data = (const uint8_t*)imelodyData;
  mockFile.size = strlen(imelodyData);
  mockFile.failAt = 16;  // Fail at second char of second line (offset 16 is 'E'
                         // in "VERSION:")

  EAS_FILE easFile;
  easFile.handle = &mockFile;
  easFile.readAt = ::mockReadAt;
  easFile.size = ::mockGetSize;

  EAS_DATA_HANDLE easData = nullptr;
  EAS_RESULT result = EAS_Init(&easData);
  ASSERT_EQ(result, EAS_SUCCESS);

  EAS_HANDLE easStream = nullptr;
  result = EAS_OpenFile(easData, &easFile, &easStream);

  if (result == EAS_SUCCESS) {
    // 5 second watchdog to detect infinite loop
    std::thread watchdog([]() {
      std::this_thread::sleep_for(std::chrono::seconds(5));
      std::cerr << "Watchdog triggered! Possible infinite loop." << std::endl;
      std::abort();
    });
    watchdog.detach();

    result = EAS_Prepare(easData, easStream);
    EXPECT_NE(result, EAS_SUCCESS);

    EAS_CloseFile(easData, easStream);
  }

  EAS_Shutdown(easData);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
