#pragma once

#include <SDCardManager.h>

#include <cstdint>
#include <memory>
#include <string>

// Encoding type constants
#define TXT_ENCODING_UNKNOWN 0
#define TXT_ENCODING_UTF8    1
#define TXT_ENCODING_GBK     2

// 宏定义常量 
#define MAX_SAVE_CHAPTER  30    // 最多存30章
#define TITLE_KEEP_LENGTH 20    // 标题截取前20个UTF8字符
#define TITLE_BUF_SIZE    64    // 标题缓冲区64字节，完美匹配你的static char title[64]
#define MAX_SAVE_PAGE 100

// 目录结构体
struct ChapterData {
    int chapterIndex;        // 章节序号
    uint32_t byteOffset;     // 字节偏移量
    char shortTitle[TITLE_BUF_SIZE]; // 截取后的标题，char数组格式
    uint32_t endOffset;      // 章节结束的字节偏移（可选，预留字段）
};

// 自动分节标题的格式（须且仅含一个 %d），由应用层按界面语言设置
inline const char* txtSectionTitleFormat = "第%d节";

class Txt {
  std::string filepath;       // 原始文件路径
  std::string effectivePath;  // 实际读取路径（UTF-8 缓存或原始文件）
  std::string cacheBasePath;
  std::string cachePath;
  bool loaded = false;
  size_t fileSize = 0;
  
  // Encoding detection: 0=unknown, 1=UTF-8, 2=GBK/GB2312
  mutable int encodingType = 0;
  
  // GBK→UTF-8 缓存
  bool convertGbkToUtf8Cache();
  std::string getUtf8CachePath() const;

  //加目录

  ChapterData chapterDataList[MAX_SAVE_CHAPTER];
  int chapterActualCount = 0;
  void splitChaptersByNewline(); 
  void saveChapterToTxt(int startChapter);
  bool loadChapterFromTxt(int startChapter);
  
  bool m_isVolumeOnlyBook = false;

  // Chapter-mode scan resume state: avoids O(n²) re-scanning from byte 0
  // when batches are requested sequentially (e.g. 0, 25, 50, ...).
  uint64_t m_scanResumeOffset = 0;    // file offset to resume scanning from
  int m_scanResumeChapterCount = 0;   // chapters found up to that offset



 public:
  explicit Txt(std::string path, std::string cacheBasePath);

  bool load();
  [[nodiscard]] const std::string& getPath() const { return filepath; }
  [[nodiscard]] const std::string& getCachePath() const { return cachePath; }
  [[nodiscard]] std::string getTitle() const;
  [[nodiscard]] size_t getFileSize() const { return fileSize; }
  [[nodiscard]] bool isVolumeOnlyBook() const { return m_isVolumeOnlyBook; }

  void setupCacheDir() const;

  // Cover image support - looks for cover.bmp/jpg/jpeg/png in same folder as txt file
  [[nodiscard]] std::string getCoverBmpPath() const;
  [[nodiscard]] bool generateCoverBmp() const;
  [[nodiscard]] std::string findCoverImage() const;

  // Read content from file (always UTF-8, GBK files auto-converted on first load)
  [[nodiscard]] bool readContent(uint8_t* buffer, size_t offset, size_t length, 
                                  bool convertToUtf8 = true, size_t* actualLen = nullptr) const;
  [[nodiscard]] bool isGbkEncoding() const { return false; } // 始终返回 false，GBK 已转为 UTF-8 缓存
  //加目录

  uint32_t getChapterOffsetByIndex(int chapterIndex) {
      for(int i = 0; i < chapterActualCount; i++) {
          if(chapterDataList[i].chapterIndex == chapterIndex) {
              return chapterDataList[i].byteOffset;
          }
      }
      return 0; // 无此章节返回0
  }
uint32_t getChapterendOffsetByIndex(int chapterIndex) {
      for(int i = 0; i < chapterActualCount; i++) {
          if(chapterDataList[i].chapterIndex == chapterIndex) {
              return chapterDataList[i].endOffset;
          }
      }
      return 0; // 无此章节返回0
  }
  std::string getChapterTitleByIndex(int chapterIndex) {
      for(int i = 0; i < chapterActualCount; i++) {
          if(chapterDataList[i].chapterIndex == chapterIndex) {
              return std::string(chapterDataList[i].shortTitle);
          }
      }
      return ""; // 无此章节返回空字符串
  }

  // Returns a direct pointer to the title buffer (no heap allocation).
  // Returns nullptr if chapter not found.
  const char* getChapterTitlePtr(int chapterIndex) {
      for(int i = 0; i < chapterActualCount; i++) {
          if(chapterDataList[i].chapterIndex == chapterIndex) {
              return chapterDataList[i].shortTitle;
          }
      }
      return nullptr;
  }

  // ✅ 补充章节存在判断接口（和上面配套，之前漏掉了，已补全）
  bool isChapterExist(int chapterIndex) {
      for(int i = 0; i < chapterActualCount; i++) {
          if(chapterDataList[i].chapterIndex == chapterIndex) {
              return true;
          }
      }
      return false;
  }

  void parseChapterIndexAndOffset(int n);


};
