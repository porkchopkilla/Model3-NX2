/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **/

/*
 * Updater.cpp
 *
 * Model3NX2 (December 2026). See Updater.h. The steps follow the updater of
 * romM2NX, by the same author.
 */

#ifdef __SWITCH2__

#include "Updater.h"

#include <switch.h>
#include <curl/curl.h>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <sys/stat.h>
#include "ReleaseInfo.h"
#include "SwitchPlatform.h"

#ifndef UPDATER_API                       // replaced in tests
#define UPDATER_API       "https://api.github.com/repos/" UPDATER_REPOSITORY "/releases/latest"
#define UPDATER_FILES     "https://github.com/" UPDATER_REPOSITORY "/releases/download/"
#define UPDATER_PROTOCOLS CURLPROTO_HTTPS
#endif

namespace Updater
{
  namespace
  {
    constexpr uint64_t kSmallest = 1024 * 1024;           // of a build of this program
    constexpr uint64_t kLargest = 256ull * 1024 * 1024;

    std::mutex s_mutex;                   // guards s_status and s_release
    Status s_status;
    ReleaseInfo::Release s_release;
    std::thread s_thread;
    std::atomic<bool> s_cancel{ false };

    void Set(State state, const std::string &message)
    {
      std::lock_guard<std::mutex> lock(s_mutex);
      s_status.state = state;
      s_status.message = message;
      if (!message.empty())
        fprintf(stderr, "Update: %s\n", message.c_str());
    }

    std::string NewFile() { return SwitchProgramPath() + ".new"; }
    std::string OldFile() { return SwitchProgramPath() + ".old"; }

    // Sockets and curl, for as long as a request takes
    class Network
    {
    public:
      Network()
      {
        const Result rc = socketInitializeDefault();
        m_sockets = R_SUCCEEDED(rc);
        // Already on in builds that log over the network
        m_ok = (m_sockets || rc == MAKERESULT(Module_Libnx, LibnxError_AlreadyInitialized)) &&
               curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
      }

      ~Network()
      {
        if (m_ok)
          curl_global_cleanup();
        if (m_sockets)
          socketExit();
      }

      bool Ok() const { return m_ok; }

    private:
      bool m_sockets, m_ok;
    };

    // False only if the console says so
    bool Connected()
    {
      if (R_FAILED(nifmInitialize(NifmServiceType_User)))
        return true;
      NifmInternetConnectionType type;
      NifmInternetConnectionStatus status;
      u32 strength = 0;
      const Result rc = nifmGetInternetConnectionStatus(&type, &strength, &status);
      nifmExit();
      return R_SUCCEEDED(rc) && status == NifmInternetConnectionStatus_Connected;
    }

    struct Answer
    {
      std::string text;                   // a small answer
      FILE *file = nullptr;               // or a file
      uint64_t limit = 1024 * 1024;
      uint64_t size = 0;
      unsigned char start[32] = {};
      Sha256Context hash;
      bool writeFailed = false;
    };

    size_t Receive(char *data, size_t one, size_t count, void *user)
    {
      Answer &a = *static_cast<Answer *>(user);
      const size_t size = one * count;
      if (a.size + size > a.limit)
        return 0;                         // stops the transfer
      if (a.file)
      {
        for (size_t i = 0; i < size && a.size + i < sizeof(a.start); i++)
          a.start[a.size + i] = (unsigned char)data[i];
        sha256ContextUpdate(&a.hash, data, size);
        if (fwrite(data, 1, size, a.file) != size)
        {
          a.writeFailed = true;
          return 0;
        }
      }
      else
        a.text.append(data, size);
      a.size += size;
      return size;
    }

    int Progress(void *user, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
    {
      const Answer &a = *static_cast<const Answer *>(user);
      if (a.file)
      {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_status.done = a.size;
      }
      return s_cancel ? 1 : 0;
    }

    CURLcode Fetch(const std::string &url, Answer &answer, long &http, std::string &detail)
    {
      CURL *c = curl_easy_init();
      if (!c)
        return CURLE_FAILED_INIT;
      char error[CURL_ERROR_SIZE] = "";
      curl_easy_setopt(c, CURLOPT_URL, url.c_str());
      curl_easy_setopt(c, CURLOPT_USERAGENT, SWITCH_APP_NAME "/" SWITCH_APP_VERSION);   // GitHub wants one
      curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);          // files are on another server
      curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
      curl_easy_setopt(c, CURLOPT_PROTOCOLS, long(UPDATER_PROTOCOLS));
      curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, long(UPDATER_PROTOCOLS));
      curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);          // the default, but it must stay so:
      curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);          // what arrives here is run
      curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
      curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 100L);       // give up after 30 seconds of nothing
      curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
      curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
      curl_easy_setopt(c, CURLOPT_ERRORBUFFER, error);
      curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, Receive);
      curl_easy_setopt(c, CURLOPT_WRITEDATA, &answer);
      curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
      curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, Progress);
      curl_easy_setopt(c, CURLOPT_XFERINFODATA, &answer);
      const CURLcode rc = curl_easy_perform(c);
      http = 0;
      curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http);
      detail = error[0] ? error : curl_easy_strerror(rc);
      curl_easy_cleanup(c);
      return rc;
    }

    std::string Reason(CURLcode rc, const std::string &detail)
    {
      switch (rc)
      {
      case CURLE_COULDNT_RESOLVE_HOST:
      case CURLE_COULDNT_CONNECT:
        return "GitHub could not be reached. Is the console online?";
      case CURLE_PEER_FAILED_VERIFICATION:
      case CURLE_SSL_CONNECT_ERROR:
        return "no secure connection to GitHub (" + detail + "). Is the console's date right?";
      case CURLE_OPERATION_TIMEDOUT:
        return "GitHub did not answer in time";
      default:
        return "the connection failed (" + detail + ")";
      }
    }

    void CheckThread(bool automatic)
    {
      // Without a network this is quick, and nobody asked
      auto fail = [automatic](const std::string &message) {
        if (automatic || s_cancel)
          fprintf(stderr, "Update: not checked: %s\n", s_cancel ? "stopped" : message.c_str());
        Set(automatic || s_cancel ? State::Idle : State::Failed, automatic || s_cancel ? "" : message);
      };

      if (!Connected())
        return fail("the console is not connected to the internet");
      Network network;
      if (!network.Ok())
        return fail("the network could not be started");

      Answer answer;
      long http;
      std::string detail;
      const CURLcode rc = Fetch(UPDATER_API, answer, http, detail);
      if (rc != CURLE_OK)
        return fail(Reason(rc, detail));
      if (http == 404)
        return Set(State::UpToDate, "no version has been published yet");
      if (http == 403 || http == 429)
        return fail("GitHub has had too many requests from this network. Try again in an hour");
      if (http != 200)
        return fail("GitHub answered with error " + std::to_string(http));

      ReleaseInfo::Release release;
      if (!ReleaseInfo::Parse(answer.text, UPDATER_FILES, SWITCH_NRO_NAME, release, detail))
        return fail(detail);
      if (ReleaseInfo::CompareVersions(release.version.c_str(), SWITCH_APP_VERSION) <= 0)
        return Set(State::UpToDate, "version " SWITCH_APP_VERSION " is the newest");
      {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_release = release;
        s_status.version = release.version;
        s_status.notes = release.notes;
      }
      Set(State::Available, "version " + release.version + " is available");
    }

    // Returns what went wrong, or nothing
    std::string DownloadTo(const std::string &path, const ReleaseInfo::Release &release)
    {
      Network network;
      if (!network.Ok())
        return "the network could not be started";

      Answer answer;
      answer.limit = kLargest;
      sha256ContextCreate(&answer.hash);
      answer.file = fopen(path.c_str(), "wb");
      if (!answer.file)
        return "could not write to the SD card (error " + std::to_string(errno) + ")";
      setvbuf(answer.file, nullptr, _IOFBF, 256 * 1024);        // the SD card is slow with small writes

      long http;
      std::string detail;
      const CURLcode rc = Fetch(release.url, answer, http, detail);
      const bool closed = fclose(answer.file) == 0;
      if (answer.writeFailed || (rc == CURLE_OK && !closed))
        return "could not write to the SD card. Is it full?";
      if (rc != CURLE_OK)
        return Reason(rc, detail);
      if (http != 200)
        return "GitHub answered with error " + std::to_string(http);

      // Is it the file that was published, all of it?
      if (answer.size < kSmallest || (release.size && answer.size != release.size))
        return "the download is not complete";
      unsigned char hash[SHA256_HASH_SIZE];
      sha256ContextGetHash(&answer.hash, hash);
      std::string hex;
      for (unsigned char byte : hash)
      {
        char two[3];
        snprintf(two, sizeof(two), "%02x", byte);
        hex += two;
      }
      if (!release.sha256.empty() && hex != release.sha256)
        return "the download is damaged (its checksum is wrong)";
      if (!ReleaseInfo::IsNro(answer.start, answer.size))
        return "the download is not a program for this console";
      struct stat st;
      if (stat(path.c_str(), &st) != 0 || uint64_t(st.st_size) != answer.size)
        return "could not write to the SD card. Is it full?";
      return "";
    }

    void DownloadThread(ReleaseInfo::Release release)
    {
      const std::string path = NewFile();
      const std::string problem = DownloadTo(path, release);
      if (problem.empty())
        return Set(State::Ready, "version " + release.version + " is downloaded");
      remove(path.c_str());
      if (s_cancel)
        Set(State::Available, "version " + release.version + " is available");
      else
        Set(State::Failed, problem);
    }

    void Join()
    {
      if (s_thread.joinable())
        s_thread.join();
      s_cancel = false;
    }
  }

  Status Get()
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_status;
  }

  bool Busy()
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_status.state == State::Checking || s_status.state == State::Downloading;
  }

  void Check(bool automatic)
  {
    if (Busy() || Get().state == State::Installed)
      return;
    Join();
    Set(State::Checking, "");
    s_thread = std::thread(CheckThread, automatic);
  }

  void Download()
  {
    if (Get().state != State::Available)
      return;
    Join();
    ReleaseInfo::Release release;
    {
      std::lock_guard<std::mutex> lock(s_mutex);
      release = s_release;
      s_status.done = 0;
      s_status.total = release.size;
    }
    Set(State::Downloading, "");
    s_thread = std::thread(DownloadThread, release);
  }

  void Cancel()
  {
    s_cancel = true;
    Join();
  }

  void Install()
  {
    if (Get().state != State::Ready)
      return;
    // At no time is there no program at all: the old one stays under another
    // name until the new one has started (SwitchPlatformInit removes it)
    const std::string path = SwitchProgramPath();
    remove(OldFile().c_str());
    if (rename(path.c_str(), OldFile().c_str()) != 0)
      return Set(State::Failed, "could not replace " + path + " (error " + std::to_string(errno) + ")");
    if (rename(NewFile().c_str(), path.c_str()) != 0)
    {
      const int error = errno;
      rename(OldFile().c_str(), path.c_str());
      return Set(State::Failed, "could not replace " + path + " (error " + std::to_string(error) + ")");
    }
    Set(State::Installed, "version " + Get().version + " is installed");
  }
}

#endif // __SWITCH2__
