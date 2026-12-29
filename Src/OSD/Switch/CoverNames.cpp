/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 ** Copyright 2003-2025 The Supermodel Team
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 ** FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 ** details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * CoverNames.cpp
 *
 * Covers with the title of a game get the name of its ROM set. See
 * CoverNames.h.
 */

#include "CoverNames.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <iostream>
#include <sys/stat.h>

namespace CoverNames
{
  namespace
  {
    const char *const kKinds[] = { ".png", ".jpg", ".jpeg" };       // what the list can show

    std::string Lower(std::string s)
    {
      for (char &c : s)
        c = char(std::tolower((unsigned char)c));
      return s;
    }

    bool IsNumber(const std::string &word)
    {
      return std::isdigit((unsigned char)word[0]) != 0;
    }

    // "The Lost World: Jurassic Park" -> lost world jurassic park. Dots and
    // apostrophes go without a gap (L.A. -> la, '98 -> 98), except in a number
    // (99.1 -> 99 1).
    std::vector<std::string> Words(const std::string &title)
    {
      std::vector<std::string> words;
      std::string word;
      const auto end = [&]() {
        if (!word.empty() && word != "the" && word != "and" && word != "ver" && word != "version")
          words.push_back(word);
        word.clear();
      };
      for (size_t i = 0; i < title.size(); i++)
      {
        const unsigned char c = title[i];
        const bool number = i > 0 && i + 1 < title.size() && std::isdigit((unsigned char)title[i - 1]) && std::isdigit((unsigned char)title[i + 1]);
        if (std::isalnum(c))
          word += char(std::tolower(c));
        else if (c == '\'' || (c == '.' && !number))
          continue;
        else
          end();
      }
      end();
      return words;
    }

    std::string Joined(const std::vector<std::string> &words)
    {
      std::string all;
      for (const std::string &w : words)
        all += w;
      return all;
    }

    // "Dirt Devils (Arcade) [!]" -> "Dirt Devils"
    std::string WithoutBrackets(const std::string &title)
    {
      std::string s;
      int depth = 0;
      for (char c : title)
      {
        if (c == '(' || c == '[')
          depth++;
        else if (c == ')' || c == ']')
          depth = std::max(depth - 1, 0);
        else if (!depth)
          s += c;
      }
      while (!s.empty() && s.back() == ' ')
        s.pop_back();
      return s;
    }

    // The part before a subtitle: "Daytona USA 2 - Power Edition". A colon
    // cannot be in the name of a file, so it may be another sign by now.
    std::string MainPart(const std::string &title)
    {
      size_t at = title.size();
      for (const char *mark : { ": ", " - ", "_ ", " _" })
        at = std::min(at, title.find(mark));
      return title.substr(0, at);
    }

    // The same games under other titles
    struct Alias { const char *title, *set; };
    const Alias kAliases[] =
    {
      { "Sega Super GT", "scud" },
      { "Sega Super GT Plus", "scudplus" },
      { "Virtua Fighter 3tb", "vf3tb" },
      { "Virtual On 2 Oratorio Tangram", "von2" },
      { "Virtual On Oratorio Tangram", "von2" },
      { "Virtual On Oratorio Tangram M.S.B.S.", "von2" },
      { "Harley Davidson L.A. Riders", "harley" },
      { "Star Wars Trilogy", "swtrilgy" },
      { "Lost World Jurassic Park", "lostwsga" },
      { "Jurassic Park The Lost World", "lostwsga" },
      // Model 2
      { "Virtual On", "von" }, { "Virtual On Cyber Troopers", "von" }, { "Cyber Troopers Virtual On Operation Moongate", "von" },
      { "House of the Dead", "hotd" }, { "Sega Rally", "srallyc" }, { "Sega Rally Championship 95", "srallyc" },
      { "Sonic the Fighters", "sfight" }, { "Sonic Championship", "schamp" }, { "Indianapolis 500", "indy500" }, { "Indy 500", "indy500" },
      { "Dynamite Deka 2", "dyndeka2" }, { "Manx TT", "manxtt" }, { "Manx TT Super Bike", "manxtt" }, { "Gunblade N.Y.", "gunblade" },
      { "Sega Touring Car", "stcc" }, { "Last Bronx Tokyo Bangaichi", "lastbrnxj" }, { "Waverunner", "waverunr" }, { "Overrev", "overrev" },
    };

    // Short names, and names as they are written in sets of bezels
    const Alias kShort[] =
    {
      { "Daytona 2", "daytona2" }, { "Daytona 2 BOTE", "daytona2" }, { "Daytona USA 2 BOTE", "daytona2" },
      { "Daytona 2 PE", "dayto2pe" }, { "Daytona USA 2 PE", "dayto2pe" }, { "Daytona 2 Power Edition", "dayto2pe" },
      { "Emergency Call", "eca" }, { "Ambulance", "eca" }, { "ECA", "eca" },
      { "FV2", "fvipers2" }, { "Get Bass Fishing", "getbass" }, { "Bass Fishing", "bassdx" },
      { "Harley Davidson", "harley" }, { "Harley", "harley" },
      { "LA Machineguns", "lamachin" }, { "LA Machine Guns", "lamachin" }, { "La Mans 24", "lemans24" }, { "Le Mans", "lemans24" },
      { "Lost World", "lostwsga" }, { "Magic Truck Adventure", "magtruck" }, { "Magical Truck", "magtruck" }, { "Magic Truck", "magtruck" },
      { "Scud Race Twin", "scud" }, { "Scud Race DX", "scuddx" }, { "Scud Race Deluxe", "scuddx" }, { "Scud", "scud" }, { "Scud Plus", "scudplus" },
      { "Sega Rally 2 Twin", "srally2" }, { "Sega Rally 2 DX", "srally2dx" }, { "Sega Rally 2 Deluxe", "srally2dx" },
      { "Spike Out FE", "spikeofe" }, { "Star Wars Arcade", "swtrilgy" }, { "Star Wars", "swtrilgy" }, { "Star Wars Trilogy", "swtrilgy" },
      { "Virtua Fighter 3 TB", "vf3tb" }, { "VF3 Team Battle", "vf3tb" }, { "Virtual On", "von2" }, { "Virtual On 2", "von2" },
      { "Cyber Troopers Virtual On", "von2" }, { "Virtual On OT", "von2" }, { "VO2", "von2" }, { "VOOT", "von2" },
      { "VS2 98", "vs298" }, { "VS2 98ed", "vs298" }, { "Virtua Striker 2 98ed", "vs298" },
      { "VS2 99", "vs299" }, { "VS2 99ed", "vs299" }, { "Virtua Striker 2 99ed", "vs299" }, { "VS2 99.1", "vs2v991" },
    };

    // The same for the Model 2 games
    const Alias kShort2[] =
    {
      { "Daytona", "daytona" }, { "Daytona USA", "daytona" }, { "VF2", "vf2" }, { "VC", "vcop" }, { "VCop", "vcop" }, { "VC2", "vcop2" }, { "VCop 2", "vcop2" },
      { "FV", "fvipers" }, { "HOTD", "hotd" }, { "House of the Dead", "hotd" }, { "Virtual On", "von" }, { "Cyber Troopers", "von" }, { "Cyber Troopers Virtual On", "von" },
      { "Sega Rally", "srallyc" }, { "Sega Rally Championship", "srallyc" }, { "Sega Rally 1995", "srallyc" }, { "Indy 500", "indy500" }, { "Manx TT", "manxtt" },
      { "Motor Raid", "motoraid" }, { "MotorRaid", "motoraid" }, { "STCC", "stcc" }, { "Sega Touring Car", "stcc" }, { "Gunblade", "gunblade" }, { "Gunblade New York", "gunblade" },
      { "Sonic the Fighters", "schamp" }, { "Sonic Championship", "schamp" }, { "Dynamite Deka 2", "dynamcop" }, { "Dynamite Cop 2", "dynamcop" }, { "DOA", "doa" }, { "BEL", "bel" },
      { "Virtua Striker 1", "vstriker" }, { "Ski Super G", "skisuprg" }, { "Water Ski", "segawski" },
      // as they are written in handsome_van's set
      { "dynaCOP", "dynamcop" }, { "dynbase97", "dynabb97" }, { "lostbronx", "lastbrnx" }, { "manxx", "manxtt" }, { "railchs2", "rchase2" },
      { "segaGT24", "sgt24h" }, { "Super GT", "sgt24h" }, { "segaGski", "skisuprg" }, { "segatourcc", "stcc" }, { "sonicchamp", "schamp" },
      { "topsktr", "topskatr" }, { "wavrunr", "waverunr" },
    };

    // Whose artwork still fits, for a game that has none and no parent with any
    struct Relative { const char *set, *other; };
    const Relative kRelatives[] = { { "bassdx", "getbass" }, { "vs2v991", "vs299" }, { "vs298", "vs2" }, { "spikeofe", "spikeout" }, { "dynabb", "dynabb97" } };

    // Games of other machines, with a name much like one that is here
    const char *const kOthers[] = { "Star Wars Arcade", "Virtual On Force", "Virtual On Marz" };

    // How well the name of a file fits a title: 1 is the same, 0 not at all. A
    // number that only one of the two has makes it another game: Daytona USA is
    // not Daytona USA 2.
    float Fits(const std::vector<std::string> &file, const std::vector<std::string> &title)
    {
      if (file.empty() || title.empty())
        return 0.0f;
      if (Joined(file) == Joined(title))
        return 1.0f;
      // Which words of one are in the other, in the same order
      size_t common = 0, at = 0;
      for (const std::string &word : file)
      {
        const auto found = std::find(title.begin() + at, title.end(), word);
        if (found == title.end())
          continue;
        at = size_t(found - title.begin()) + 1;
        common++;
      }
      const auto numbers = [](const std::vector<std::string> &words) {
        std::vector<std::string> n;
        for (const std::string &w : words)
        {
          if (IsNumber(w))
            n.push_back(w);
        }
        return n;
      };
      if (numbers(file) != numbers(title))
        return 0.0f;
      // All of the title and something behind it, or most of it
      const bool begins = title.size() >= 2 && file.size() > title.size() && std::equal(title.begin(), title.end(), file.begin());
      if (begins)
        return 0.7f + 0.2f * float(title.size()) / float(file.size());
      const float part = float(common) / float(std::max(file.size(), title.size()));
      return common == std::min(file.size(), title.size()) && part >= 0.65f ? 0.9f * part : 0.0f;
    }

    // Fits() for whole titles, and for those with a subtitle that the other one
    // does not have
    float FitsTitle(const std::string &file, const std::string &title)
    {
      const std::vector<std::string> f = Words(file), t = Words(title);
      float best = Fits(f, t);
      const std::vector<std::string> mainFile = Words(MainPart(file)), mainTitle = Words(MainPart(title));
      const auto numbers = [](const std::vector<std::string> &all, size_t from) {
        return std::any_of(all.begin() + std::min(from, all.size()), all.end(), IsNumber);
      };
      // One of the two has no subtitle. With two different ones they are
      // different games: Battle on the Edge, Power Edition.
      if (mainTitle.size() < t.size() && mainFile.size() == f.size())
        best = std::max(best, 0.80f * Fits(f, mainTitle));
      if (mainFile.size() < f.size() && mainTitle.size() == t.size() && !numbers(f, mainFile.size()))
        best = std::max(best, 0.85f * Fits(mainFile, t));
      return best;
    }

    bool Exists(const std::string &path)
    {
      struct stat st;
      return stat(path.c_str(), &st) == 0;
    }

    bool Read(const std::string &path, std::string &data)
    {
      FILE *file = fopen(path.c_str(), "rb");
      if (!file)
        return false;
      char buffer[16384];
      size_t n;
      data.clear();
      while ((n = fread(buffer, 1, sizeof(buffer), file)) > 0)
        data.append(buffer, n);
      const bool good = !ferror(file);
      fclose(file);
      return good;
    }

    bool Write(const std::string &path, const std::string &data)
    {
      FILE *file = fopen(path.c_str(), "wb");
      if (!file)
        return false;
      const bool good = fwrite(data.data(), 1, data.size(), file) == data.size();
      const bool closed = fclose(file) == 0;
      if (!good || !closed)
        remove(path.c_str());
      return good && closed;
    }

    // Makes room for a new picture of a set. The old ones are kept, in
    // "Replaced". The Switch does not rename over a file that is there.
    bool PutAside(const std::string &folder, const std::string &file)
    {
      const std::string aside = folder + "Replaced/" + file;
      mkdir((folder + "Replaced").c_str(), 0777);
      remove(aside.c_str());
      return rename((folder + file).c_str(), aside.c_str()) == 0;
    }

    bool MakeRoom(const std::string &folder, const std::string &set)
    {
      for (const char *kind : kKinds)
      {
        if (Exists(folder + set + kind) && !PutAside(folder, set + kind))
          return false;
      }
      return true;
    }
  }

  std::vector<std::string> SetsFor(const std::string &name, const std::map<std::string, Game> &games, const std::set<std::string> &installed)
  {
    const std::string title = WithoutBrackets(name);
    std::map<std::string, const Game *> sets;
    for (const auto &g : games)
      sets[g.second.name] = &g.second;

    std::vector<const Game *> found;
    // The name of a set, with something behind it
    const auto named = sets.find(Lower(title));
    if (named != sets.end())
      return { named->first };
    for (const char *other : kOthers)
    {
      if (Joined(Words(other)) == Joined(Words(title)))
        return {};
    }

    float best = 0.6f;
    const auto take = [&](const Game *game, float fits) {
      if (fits < best - 0.001f)
        return;
      if (fits > best + 0.001f)
        found.clear();
      best = std::max(best, fits);
      if (std::find(found.begin(), found.end(), game) == found.end())
        found.push_back(game);
    };
    for (const auto &g : sets)
      take(g.second, FitsTitle(title, g.second->title));
    for (const Alias &a : kAliases)
    {
      const auto g = sets.find(a.set);
      const float fits = g != sets.end() ? Fits(Words(title), Words(a.title)) : 0.0f;
      if (fits < 1.0f)
        continue;
      for (const auto &other : sets)      // and all with the same title
      {
        if (other.second->title == g->second->title)
          take(other.second, fits);
      }
    }
    if (found.empty())
      return {};

    // A game without a cover shows the one of its parent. So a parent that is
    // among them is enough for all its versions.
    const auto has = [&](const std::string &set) {
      return std::any_of(found.begin(), found.end(), [&](const Game *g) { return g->name == set; });
    };
    std::set<std::string> titles, needed, others;
    for (const Game *g : found)
    {
      const std::string set = !g->parent.empty() && has(g->parent) ? g->parent : g->name;
      (installed.count(g->name) ? needed : others).insert(set);
      if (set == g->name)
        titles.insert(g->title);
    }
    // Fits different games just as well
    if (titles.size() > 1)
      return {};
    if (needed.empty())           // whichever of them comes later
      needed = others;
    return std::vector<std::string>(needed.begin(), needed.end());
  }

  int Suits(const std::string &name, const Game &game, const std::map<std::string, Game> &games)
  {
    const auto find = [&](const std::string &set) -> const Game * {
      const auto g = std::find_if(games.begin(), games.end(), [&](const auto &other) { return other.second.name == set; });
      return g != games.end() ? &g->second : nullptr;
    };
    std::vector<std::string> sets;
    const std::string joined = Joined(Words(WithoutBrackets(name)));
    if (joined.empty())
      return 0;
    const auto shortNames = [&](const auto &list) {
      for (const Alias &a : list)
      {
        if (Joined(Words(a.title)) == joined)
          sets.push_back(a.set);
      }
    };
    // "Virtual On" is either machine's
    if (game.platform == Game::PLATFORM_MODEL2)
      shortNames(kShort2);
    else
      shortNames(kShort);
    if (sets.empty())
      sets = SetsFor(name, games, { game.name });

    const Game *parent = find(game.parent);
    int best = 0;
    // The name of the set itself comes before any title: next to a "Virtual On"
    // for the Model 3 game, von is the older one's
    const std::string plain = Lower(WithoutBrackets(name));
    if (plain == game.name)
      best = 6;
    else if (parent && plain == parent->name && parent->title == game.title)
      best = 5;
    for (const std::string &set : sets)
    {
      const Game *shown = find(set);
      if (!shown)
        continue;
      const bool same = shown->title == game.title;
      if (set == game.name)
        best = std::max(best, 4);
      else if (same && set != "srally2dx" && set != "scuddx")
        best = std::max(best, 3);
      else if (same || (parent && shown->title == parent->title))
        best = std::max(best, 2);
      for (const Relative &r : kRelatives)
      {
        if ((game.name == r.set || game.parent == r.set) && set == r.other)
          best = std::max(best, 1);
      }
    }
    return best;
  }

  Result Rename(const std::string &path, const std::map<std::string, Game> &games, const std::set<std::string> &installed)
  {
    Result result;
    const std::string folder = path.empty() || path.back() == '/' ? path : path + "/";
    std::set<std::string> sets;
    for (const auto &g : games)
      sets.insert(g.second.name);

    struct Picture { std::string file, kind; std::vector<std::string> sets; bool exact; };
    std::vector<Picture> pictures;
    DIR *dir = opendir(folder.c_str());
    if (!dir)
      return result;
    while (const dirent *entry = readdir(dir))
    {
      const std::string file = entry->d_name;
      const size_t dot = file.rfind('.');
      if (dot == std::string::npos || dot == 0)       // "._name" is from a Mac
        continue;
      const std::string stem = file.substr(0, dot), kind = Lower(file.substr(dot));
      const bool webp = kind == ".webp";
      if (file[0] == '.' || (!webp && std::none_of(std::begin(kKinds), std::end(kKinds), [&](const char *k) { return kind == k; })))
        continue;
      if (!webp && sets.count(Lower(stem)))
        continue;                                     // as it should be
      const std::vector<std::string> names = SetsFor(stem, games, installed);
      if (names.empty())
        result.unknown.push_back(file);
      else if (webp)
        result.webp.push_back(file);
      else
      {
        const auto same = [&](const auto &g) { return Joined(Words(g.second.title)) == Joined(Words(stem)); };
        pictures.push_back({ file, kind, names, std::any_of(games.begin(), games.end(), same) });
      }
    }
    closedir(dir);

    // Two pictures for one game: the one with exactly its title
    std::sort(pictures.begin(), pictures.end(), [](const Picture &a, const Picture &b) {
      return a.exact != b.exact ? a.exact : a.file < b.file;
    });
    std::set<std::string> done;
    for (const Picture &p : pictures)
    {
      std::vector<std::string> names;
      for (const std::string &set : p.sets)
      {
        if (!done.count(set))
          names.push_back(set);
      }
      if (names.empty())
      {
        // Would only take the place of the better one next time
        if (PutAside(folder, p.file))
          std::cerr << "Covers: " << p.file << " is a second one for " << p.sets[0] << ", now in Replaced" << std::endl;
        continue;
      }
      const std::string from = folder + p.file, there = folder + names[0] + p.kind;
      std::string data, old;
      bool good = true;
      const auto isThere = [&](const std::string &set) {
        const std::string to = folder + set + p.kind;
        return Exists(to) && Read(to, old) && old == data;
      };
      // Often romM2NX has fetched the same picture once more
      const bool any = std::any_of(names.begin(), names.end(), [&](const std::string &set) { return Exists(folder + set + p.kind); });
      if (any || names.size() > 1)
        good = Read(from, data) && !data.empty();
      if (good && any && std::all_of(names.begin(), names.end(), isThere))
      {
        good = remove(from.c_str()) == 0;
      }
      else
      {
        // Further versions of the game, which do not look for the first name
        for (size_t i = 1; good && i < names.size(); i++)
          good = MakeRoom(folder, names[i]) && Write(folder + names[i] + p.kind, data);
        good = good && MakeRoom(folder, names[0]) && rename(from.c_str(), there.c_str()) == 0;
      }
      if (!good)
      {
        result.failed.push_back(p.file);
        std::cerr << "Covers: " << p.file << " could not be renamed to " << names[0] << p.kind << std::endl;
        continue;
      }
      done.insert(names.begin(), names.end());
      result.renamed++;
      std::cerr << "Covers: " << p.file << " is now ";
      for (size_t i = 0; i < names.size(); i++)
        std::cerr << (i ? ", " : "") << names[i] << p.kind;
      std::cerr << std::endl;
    }
    const auto list = [](const char *what, const std::vector<std::string> &files) {
      if (files.empty())
        return;
      std::cerr << "Covers: " << what << ":";
      for (size_t i = 0; i < files.size() && i < 20; i++)
        std::cerr << (i ? ", " : " ") << files[i];
      std::cerr << (files.size() > 20 ? "..." : "") << std::endl;
    };
    list("no game found for", result.unknown);
    list("WebP cannot be shown", result.webp);
    return result;
  }
}
