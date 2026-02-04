#include <gtest/gtest.h>

#include "client/journal.h"
#include "sidequest/network/serialisable_quest.h"
#include "server/storage/database.h"

using namespace Sidequest;
using namespace Sidequest::Server;

TEST(ClientJournalEntryTest, CreateEntryFromQuest)
{
    SerialisableQuest quest;
    quest.id = -1; // temporäre ID
    quest.set_title("Offline Quest");

    journalEntry entry(Operation::Create, quest);

    EXPECT_EQ(entry.quest_id, -1);
    EXPECT_EQ(entry.operation, Operation::Create);
    EXPECT_GT(entry.timestamp, 0);
    EXPECT_FALSE(entry.quest_data_json.empty());
}

TEST(ClientJournalTest, InsertAndReadUnsyncedEntry)
{
    Database db(":memory:");

    db.execute_sql_statement(R"(
        CREATE TABLE journal_entry (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER,
            operation TEXT,
            quest_id INTEGER,
            quest_data_json TEXT,
            timestamp INTEGER,
            synced INTEGER DEFAULT 0
        );
    )");

    journal journal(1, &db);

    SerialisableQuest quest;
    quest.id = -1;
    quest.set_title("Offline Quest");

    journalEntry entry(Operation::Create, quest);
    journal.add_entry(entry);

    auto entries = journal.get_unsynced_entries();

    ASSERT_EQ(entries.size(), 1);
    EXPECT_EQ(entries[0].operation, Operation::Create);
    EXPECT_EQ(entries[0].quest_id, -1);
}

TEST(ClientJournalTest, MultipleOfflineChanges)
{
    Database db(":memory:");
    db.execute_sql_statement(R"(
        CREATE TABLE journal_entry (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER,
            operation TEXT,
            quest_id INTEGER,
            quest_data_json TEXT,
            timestamp INTEGER,
            synced INTEGER DEFAULT 0
        );
    )");

    journal journal(1, &db);

    SerialisableQuest quest;
    quest.id = -1;

    journal.add_entry(journalEntry(Operation::Create, quest));
    quest.set_title("A");
    journal.add_entry(journalEntry(Operation::Update, quest));
    quest.set_title("B");
    journal.add_entry(journalEntry(Operation::Update, quest));

    auto entries = journal.get_unsynced_entries();
    EXPECT_EQ(entries.size(), 3);
}
