// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

// AI-feature regression gate over the shipped resources: smart
// candidates, autocorrect, next-word prediction, learnt words,
// Roman->Bangla model entries (BanglaTLit, MIT) and typo correction.
// Each test loads the real resource files so a data regression fails
// here, not on the user's PC.

#include "ImeEngine.h"
#include "SuggestionEngine.h"
#include "test_framework.h"

#include <algorithm>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>
#include <vector>

using namespace suborno::engine;

namespace {

std::string ReadAsset(const char *relative) {
  const std::ifstream in(suborno::test::AssetPath(relative), std::ios::binary);
  std::ostringstream buffer;
  buffer << in.rdbuf();
  return buffer.str();
}

bool ContainsText(const std::vector<std::string> &items, const std::string &text) {
  return std::ranges::find(items, text) != items.end();
}

bool ContainsSuggestion(const std::vector<Suggestion> &items, const std::string &text) {
  return std::ranges::any_of(items, [&text](const Suggestion &item) { return item.text == text; });
}

} // namespace

SUBORNO_TEST(AiFeatures, RomanModelEntriesReachCandidates) {
  // "aaay" -> আয় and "aabashk" -> আবশ্যক exist only in the BanglaTLit
  // model merged into the lexicon on 2026-12-27; before the merge the
  // suggestion layer could not offer them.
  SuggestionEngine engine;
  EXPECT_TRUE(engine.LoadLexiconTsv(ReadAsset("suggestion/lexicon.tsv")));
  // 62,717 TSV rows; nukta normalization merges a few duplicate forms.
  EXPECT_TRUE(engine.LexiconSize() >= 62000);
  EXPECT_TRUE(ContainsSuggestion(engine.Correct("aaay", 6), "আয়"));
  EXPECT_TRUE(ContainsSuggestion(engine.Correct("aabashk", 6), "আবশ্যক"));
  EXPECT_TRUE(ContainsSuggestion(engine.Complete("aabash", 6), "আবশ্যক"));
}

SUBORNO_TEST(AiFeatures, TypoCorrectionAndSmartCandidate) {
  SuggestionEngine engine;
  EXPECT_TRUE(engine.LoadLexiconTsv(ReadAsset("suggestion/lexicon.tsv")));
  // One-edit typo of "bangla" still surfaces বাংলা.
  EXPECT_TRUE(ContainsSuggestion(engine.Correct("bangal", 6), "বাংলা"));
  // Prefix completion is frequency ranked and non-empty.
  const auto completions = engine.Complete("bang", 6);
  EXPECT_TRUE(!completions.empty());
  EXPECT_TRUE(ContainsSuggestion(completions, "বাংলা"));
}

SUBORNO_TEST(AiFeatures, NextWordAutocorrectAndLearntWord) {
  ImeEngine ime;
  EXPECT_TRUE(
      ime.LoadAutoCorrectDictionary(suborno::test::AssetPath("dictionaries/autocorrect.tsv")));
  EXPECT_TRUE(ime.LoadSuggestionData(ReadAsset("suggestion/lexicon.tsv"),
                                     ReadAsset("suggestion/nextword.tsv")));

  // Autocorrect rule valo -> bhalO converts to ভালো.
  EXPECT_EQ(ime.ConvertString("valo", true), "ভালো");

  // Next-word prediction from the shipped bigram table.
  const auto predicted = ime.PredictNextWords("আমি");
  EXPECT_TRUE(!predicted.empty());

  // Learnt choice is promoted to the front of the candidate list.
  ime.RecordCandidateChoice("kala", "কলা");
  for (const char c : std::string("kala")) {
    ime.ProcessChar(c);
  }
  const auto candidates = ime.BuildCandidates();
  EXPECT_TRUE(!candidates.empty());
  EXPECT_EQ(candidates.front(), "কলা");
  EXPECT_TRUE(ContainsText(candidates, "kala")); // raw escape hatch
  ime.ProcessCancel();
}

SUBORNO_TEST(AiFeatures, SpellSuspectAndSyntaxCheck) {
  ImeEngine ime;
  EXPECT_TRUE(ime.LoadSuggestionData(ReadAsset("suggestion/lexicon.tsv"),
                                     ReadAsset("suggestion/nextword.tsv")));
  // Known word: no red underline.
  for (const char c : std::string("bangla")) {
    ime.ProcessChar(c);
  }
  EXPECT_FALSE(ime.CompositionSpellSuspect());
  ime.ProcessCancel();
  // Typo "bangal" composes to an unknown form with a known close
  // correction (বাংলা): flagged for the red squiggle.
  for (const char c : std::string("bangal")) {
    ime.ProcessChar(c);
  }
  EXPECT_TRUE(ime.CompositionSpellSuspect());
  ime.ProcessCancel();

  // Syntax: repeated word, space before danda, glued danda.
  const auto repeated = CheckBanglaSyntax("আমি আমি যাব।");
  EXPECT_TRUE(repeated.size() == 1);
  EXPECT_TRUE(repeated.front().kind == SyntaxIssue::Kind::RepeatedWord);
  const auto spaced = CheckBanglaSyntax("আমি যাব ।");
  EXPECT_TRUE(spaced.size() == 1);
  EXPECT_TRUE(spaced.front().kind == SyntaxIssue::Kind::SpaceBeforePunctuation);
  const auto glued = CheckBanglaSyntax("শেষ।পরের বাক্য");
  EXPECT_TRUE(glued.size() == 1);
  EXPECT_TRUE(glued.front().kind == SyntaxIssue::Kind::MissingSpaceAfterDanda);
  EXPECT_TRUE(CheckBanglaSyntax("আমার সোনার বাংলা আমি তোমায় ভালোবাসি।").empty());
}

SUBORNO_TEST(AiFeatures, DocumentSpellingGrammarAndContext) {
  ImeEngine ime;
  EXPECT_TRUE(ime.LoadSuggestionData(ReadAsset("suggestion/lexicon.tsv"),
                                     ReadAsset("suggestion/nextword.tsv")));
  // Clean document with danda: no issue, and no hang on the danda.
  EXPECT_TRUE(ime.CheckDocumentText("আমার সোনার বাংলা আমি তোমায় ভালোবাসি।").empty());
  // Unknown long word is a spelling issue over its exact byte range.
  const std::string doc = "আমি ভুলবানানশব্দ লিখেছি।";
  const auto issues = ime.CheckDocumentText(doc);
  const bool spelling = std::ranges::any_of(issues, [&](const SyntaxIssue &issue) {
    return issue.kind == SyntaxIssue::Kind::Spelling &&
           doc.substr(issue.begin, issue.end - issue.begin) == "ভুলবানানশব্দ";
  });
  EXPECT_TRUE(spelling);
  // Grammar: double space and glued comma.
  const auto grammar = CheckBanglaSyntax("ভালো,কেমন  আছো");
  EXPECT_TRUE(std::ranges::any_of(grammar, [](const SyntaxIssue &issue) {
    return issue.kind == SyntaxIssue::Kind::MissingSpaceAfterPunctuation;
  }));
  EXPECT_TRUE(std::ranges::any_of(grammar, [](const SyntaxIssue &issue) {
    return issue.kind == SyntaxIssue::Kind::DoubleSpace;
  }));
  // Decimal numbers are never grammar errors.
  EXPECT_TRUE(CheckBanglaSyntax("দাম 3.5 টাকা").empty());
  // Context (two-word) prediction returns suggestions.
  EXPECT_TRUE(!ime.PredictNextWords("আমি", "বাংলা").empty());
  // Learnt word is never spelling-flagged in a document.
  ime.RecordCandidateChoice("bhulbanan", "ভুলবানানশব্দ");
  const auto afterLearn = ime.CheckDocumentText(doc);
  EXPECT_TRUE(std::ranges::none_of(afterLearn, [](const SyntaxIssue &issue) {
    return issue.kind == SyntaxIssue::Kind::Spelling;
  }));
}

SUBORNO_TEST(AiFeatures, QueryCacheInvalidatesOnLoad) {
  SuggestionEngine engine;
  EXPECT_TRUE(engine.LoadLexiconTsv("amar\tআমার\t100\n"));
  EXPECT_TRUE(ContainsSuggestion(engine.Complete("am", 3), "আমার"));
  // Same query again is served from the RAM cache; a reload must not
  // serve the stale result.
  EXPECT_TRUE(engine.LoadLexiconTsv("amra\tআমরা\t100\n"));
  const auto after = engine.Complete("am", 3);
  EXPECT_TRUE(ContainsSuggestion(after, "আমরা"));
  EXPECT_TRUE(!ContainsSuggestion(after, "আমার"));
  // Next-word row order is stable best-first after the load index.
  EXPECT_TRUE(engine.LoadNextWordTsv("আমি\tভালো\t5\nআমি\tবাংলা\t50\nআমি\tভালো\t9\n"));
  const auto next = engine.PredictNext("আমি", 3);
  EXPECT_TRUE(next.size() == 2);
  EXPECT_EQ(next.front().text, "বাংলা");
}
