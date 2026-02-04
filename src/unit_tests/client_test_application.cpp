#include <gtest/gtest.h>
#include <cstdio>

#include "client/client_application.h"
#include "client/journal.h"
#include "client/journal_entry.h"
#include "network/serialisable_user.h"
#include "server/model/server_user.h"
#include "server_application.h"
#include "storage/database.h"
#include "network/client_stubs.h"
#include "network/serialisable_quest.h"

using namespace Sidequest;
using namespace Sidequest::Client;

class ClientApplicationTest : public ::testing::Test {
protected:
    ClientApplicationTest() {}
    ~ClientApplicationTest() override {}

    void SetUp() override {
        database = new Server::Database(":memory:");
        database->execute_sql_statement("CREATE TABLE user(id INTEGER PRIMARY KEY AUTOINCREMENT, email TEXT unique, display_name TEXT, password TEXT);");
        database->execute_sql_statement("CREATE TABLE quest(id INTEGER PRIMARY KEY AUTOINCREMENT, status TEXT, title TEXT, description TEXT, owner INTEGER, editor INTEGER, parent INTEGER, created_at INTEGER, updated_at INTEGER, is_deleted INTEGER);");

        server = new Server::ServerApplication("localhost", 8080, database);
        thread = std::thread( &Server::ServerApplication::run, server);

        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        // Ensure any lingering client DB is removed so each test starts with a clean journal
        std::remove("client.db");
        client = new Client::ClientApplication("localhost", 8080);
    }

    void TearDown() override {
        server->stop();
        thread.join();
        delete(server);
    
        delete(database);
        delete(client);
    
        std::remove("client.db");
    }


    Server::Database* database;
    Server::ServerApplication* server;
    std::thread thread;
    Client::ClientApplication* client;
};

using namespace Sidequest;
using namespace Sidequest::Client;

TEST_F(ClientApplicationTest, CreateQuestCreatesJournalEntryAfterLogin)
{
    // Create user directly in server DB (so password is stored)
    auto db_user = new Sidequest::Server::ServerUser(database, "test@local", "Test User", "password123");
    db_user->create_on_database();
    auto id = db_user->id;
    delete(db_user);

    ASSERT_TRUE(client->login("test@local", "password123"));

    auto quest = client->create_quest("Test Quest", "", nullptr, nullptr);
    ASSERT_NE(quest, nullptr);

    auto entries = client->journal_for_test()->get_unsynced_entries();
    ASSERT_EQ(entries.size(), 1);
    EXPECT_EQ(entries[0].operation, Operation::Create);
}

TEST_F(ClientApplicationTest, UpdateQuestCreatesJournalEntryAfterLogin)
{
    // Create user directly in server DB (so password is stored)
    auto db_user = new Sidequest::Server::ServerUser(database, "update@local", "Update User", "pw");
    db_user->create_on_database();
    auto id = db_user->id;
    delete(db_user);

    ASSERT_TRUE(client->login("update@local", "pw"));

    auto quest = client->create_quest("Initial", "", nullptr, nullptr);
    ASSERT_NE(quest, nullptr);

    client->update_quest_title(*quest, "Updated Title");

    auto entries = client->journal_for_test()->get_unsynced_entries();
    ASSERT_EQ(entries.size(), 2);
    EXPECT_EQ(entries[1].operation, Operation::Update);
}

TEST_F(ClientApplicationTest, LogoutClearsJournal)
{
    auto db_user = new Sidequest::Server::ServerUser(database, "logout@local", "Logout User", "pw");
    db_user->create_on_database();
    delete db_user;

    ASSERT_TRUE(client->login("logout@local", "pw"));

    auto quest = client->create_quest("Quest", "", nullptr, nullptr);
    ASSERT_NE(quest, nullptr);

    client->logout();

    EXPECT_EQ(client->journal_for_test(), nullptr);
}

TEST_F(ClientApplicationTest, NoJournalEntryWithoutLogin)
{
    auto quest = client->create_quest("Should Fail", "", nullptr, nullptr);
    EXPECT_EQ(quest, nullptr);
}

TEST_F(ClientApplicationTest, MultipleUpdatesCreateMultipleJournalEntries)
{
    auto db_user = new Sidequest::Server::ServerUser(database, "multi@local", "Multi User", "pw");
    db_user->create_on_database();
    delete db_user;

    ASSERT_TRUE(client->login("multi@local", "pw"));

    auto quest = client->create_quest("Initial", "", nullptr, nullptr);
    client->update_quest_title(*quest, "A");
    client->update_quest_title(*quest, "B");

    auto entries = client->journal_for_test()->get_unsynced_entries();

    ASSERT_EQ(entries.size(), 3);
    EXPECT_EQ(entries[0].operation, Operation::Create);
    EXPECT_EQ(entries[1].operation, Operation::Update);
    EXPECT_EQ(entries[2].operation, Operation::Update);
}

TEST_F(ClientApplicationTest, JournalEntriesAreUserScoped)
{
    auto u1 = new Sidequest::Server::ServerUser(database, "u1@local", "U1", "pw");
    u1->create_on_database();
    delete u1;

    auto u2 = new Sidequest::Server::ServerUser(database, "u2@local", "U2", "pw");
    u2->create_on_database();
    delete u2;

    ASSERT_TRUE(client->login("u1@local", "pw"));
    client->create_quest("Quest U1", "", nullptr, nullptr);
    client->logout();

    ASSERT_TRUE(client->login("u2@local", "pw"));
    client->create_quest("Quest U2", "", nullptr, nullptr);

    auto entries = client->journal_for_test()->get_unsynced_entries();
    ASSERT_EQ(entries.size(), 1);
}

TEST_F(ClientApplicationTest, JournalTimestampsIncrease)
{
    auto db_user = new Sidequest::Server::ServerUser(database, "time@local", "Time User", "pw");
    db_user->create_on_database();
    delete db_user;

    ASSERT_TRUE(client->login("time@local", "pw"));

    auto quest = client->create_quest("Initial", "", nullptr, nullptr);

    // Wait until the system time (seconds) advances to avoid equal timestamps
    auto entries_after_create = client->journal_for_test()->get_unsynced_entries();
    auto create_ts = entries_after_create.back().timestamp;
    while (std::time(nullptr) == create_ts) std::this_thread::sleep_for(std::chrono::milliseconds(100));

    client->update_quest_title(*quest, "A");

    auto entries = client->journal_for_test()->get_unsynced_entries();

    ASSERT_EQ(entries.size(), 2);
    EXPECT_LT(entries[0].timestamp, entries[1].timestamp);
}


