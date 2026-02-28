#include <gtest/gtest.h>
#include <thread>
#include <chrono>
#include <iostream>

#include <set>

#include "server_application.h"
#include "storage/database.h"
#include "server/model/server_user.h"
#include "server/model/server_quest.h"
#include "client/client_application.h"
#include "client/journal_entry.h"
#include "sidequest/network/serialisable_quest.h"

using namespace Sidequest;
using namespace Sidequest::Server;
using namespace Sidequest::Client;

class ClientServerSyncTest : public ::testing::Test {
protected:


    void SetUp() override {
        // Server-Datenbank
        server_database = new Server::Database(":memory:");
        server_database->execute_sql_statement(
            "CREATE TABLE user("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "email TEXT UNIQUE,"
            "display_name TEXT,"
            "password TEXT);"
        );
        server_database->execute_sql_statement(
            "CREATE TABLE quest("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "status TEXT,"
            "title TEXT,"
            "description TEXT,"
            "owner INTEGER,"
            "editor INTEGER,"
            "parent INTEGER,"
            "created_at INTEGER,"
            "updated_at INTEGER,"
            "is_deleted INTEGER);"
        );
        server_database->execute_sql_statement(
            "CREATE TABLE journal_entry("
            "id INTEGER PRIMARY KEY AUTOINCREMENT," 
            "user_id INTEGER,"
            "operation TEXT,"
            "quest_id INTEGER,"
            "quest_data_json TEXT,"
            "timestamp INTEGER);"
        );

        server = new ServerApplication("localhost", 8080, server_database);
        serverThread = std::thread(&ServerApplication::run, server);

        std::this_thread::sleep_for(std::chrono::milliseconds(100));

    }

    void TearDown() override {
        server->stop();
        serverThread.join();
        delete server;
        delete server_database;

        // Clean up client database files and empty tables
        std::vector<std::string> db_patterns = {
            "client_database_test1_CreateQuestIsSyncedToServer",
            "client_database_test2_UpdateQuestIsSyncedToServer",
            "client_database_test3_SyncIsIdempotent",
            "client_database_test4_LastWriteWinsOnServer",
            "client_database_test5_CreateQuestWithParentIsSynced",
            "client_database_test6_NullDescriptionDoesNotCrash",
            "client_database_test7_UpdateWithoutCreateDoesNotInsert",
            "client1_database_test8_UserCannotUpdateForeignQuest",
            "client2_database_test8_UserCannotUpdateForeignQuest",
            "client_database_test9_EmptyJournalSyncDoesNotCrash",
            "client1_database_test10_TwoClientsPullSync",
            "client2_database_test10_TwoClientsPullSync",
            "client1_database_test11_MultiClient_MultiQuest_AsyncSync",
            "client2_database_test11_MultiClient_MultiQuest_AsyncSync",
            "client1_database_test12_ManyQuests_PartialSync",
            "client2_database_test12_ManyQuests_PartialSync",
            "client_database_test_DeleteIsIdempotent",
            "client1_database_test_MultiClient_DeletesAndConflicts",
            "client2_database_test_MultiClient_DeletesAndConflicts"
        };
        for (const auto& db : db_patterns) {
            // Versuche, die Tabellen zu leeren, falls die Datei existiert
            FILE* f = fopen(db.c_str(), "r+");
            if (f) {
                fclose(f);
                try {
                    Sidequest::Server::Database client_db(db);
                    client_db.execute_sql_statement("DELETE FROM journal_entry;");
                    client_db.execute_sql_statement("DELETE FROM quest;");
                    client_db.execute_sql_statement("DELETE FROM user;");
                } catch (...) {
                    // Ignoriere Fehler beim Leeren
                }
            }
            std::remove(db.c_str());
        }
    }

    Database* server_database;
    ServerApplication* server;
    std::thread serverThread;
};

TEST_F(ClientServerSyncTest, CreateQuestIsSyncedToServer)
{
    auto user = new ServerUser(server_database, "sync@local", "Sync User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client1("localhost", 8080, "client_database_test1_CreateQuestIsSyncedToServer");

    ASSERT_TRUE(client1.login("sync@local", "pw"));
    std::cout << "After login" << std::endl;

    auto quest = client1.create_quest("Synced Quest", "");
    client1.sync_journal();
    std::cout << "After sync_journal" << std::endl;

    try {
        std::cout << "Creating query..." << std::endl;
        Sidequest::Server::Query server_q(server_database, "SELECT COUNT(*) as quest_count FROM quest;");
        std::cout << "Query created, calling next_row()..." << std::endl;
        server_q.next_row();
        std::cout << "next_row() done" << std::endl;
        if (server_q.has_rows()) {
            std::cout << "Has rows, getting count..." << std::endl;
            int count = server_q.int_value("quest_count");
            std::cout << "Server quest count: " << count << std::endl;
            EXPECT_EQ(count, 1);
        } else {
            std::cout << "No rows returned from server" << std::endl;
            FAIL() << "No rows returned from quest count query";
        }
    } catch (const std::exception& ex) {
        std::cerr << "Test query exception: " << ex.what() << std::endl;
        throw;
    }
}

TEST_F(ClientServerSyncTest, UpdateQuestIsSyncedToServer)
{
    auto user = new ServerUser(server_database, "update@local", "Update User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client1("localhost", 8080, "client_database_test2_UpdateQuestIsSyncedToServer");

    ASSERT_TRUE(client1.login("update@local", "pw"));

    auto quest = client1.create_quest("Initial Title", "", nullptr, nullptr);
    client1.sync_journal();

    
    // Nach dem Sync: Quest mit gemappter ID auns Client-DB neu laden
    Sidequest::Server::Query client_id_query(client1.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
    client_id_query.bind(1, "Initial Title");
    client_id_query.next_row();
    int mapped_id = client_id_query.int_value("id");

    std::cout << mapped_id << std::endl;


    SerialisableQuest updated_quest;
    updated_quest.id = mapped_id;
    updated_quest.title = "Initial Title";
    updated_quest.description = "";
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    client1.update_quest_title(updated_quest, "Updated Title");
    std::this_thread::sleep_for(std::chrono::seconds(1));    
    client1.sync_journal();
    

    Sidequest::Server::Query q(server_database, "SELECT title FROM quest WHERE id = ? AND is_deleted = 0;");
    q.bind(1, mapped_id);
    q.next_row();
    if (q.has_rows()) {
        std::cout << "Server quest row: title='" << q.text_value("title") << "', owner=" << q.int_value("owner") << ", editor=" << q.int_value("editor") << ", updated_at=" << q.int_value("updated_at") << ", is_deleted=" << q.int_value("is_deleted") << std::endl;
    } else {
        std::cout << "No quest row found for id=" << mapped_id << std::endl;
    }
    std::string server_title = q.has_rows() ? q.text_value("title") : "";
    EXPECT_EQ(server_title, "Updated Title");
}

TEST_F(ClientServerSyncTest, SyncIsIdempotent)
{
    auto user = new ServerUser(server_database, "idem@local", "Idem User", "pw");
    user->create_on_database();
    delete user;

    auto client = ClientApplication("localhost", 8080, "client_database_test3_SyncIsIdempotent");

    ASSERT_TRUE(client.login("idem@local", "pw"));

    client.create_quest("Idempotent Quest", "", nullptr, nullptr);

    client.sync_journal();
    client.sync_journal(); // second sync

    // Nach dem Sync: Quest mit gemappter ID aus Client-DB neu laden
    Sidequest::Server::Query client_id_query(client.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
    client_id_query.bind(1, "Idempotent Quest");
    client_id_query.next_row();
    int mapped_id = client_id_query.int_value("id");

    Sidequest::Server::Query q(client.database_for_test(), "SELECT COUNT(*) as quest_count FROM quest WHERE id = ?;");
    q.bind(1, mapped_id);
    q.next_row();

    EXPECT_EQ(q.int_value("quest_count"), 1);
}

TEST_F(ClientServerSyncTest, LastWriteWinsOnServer)
{
    auto user = new ServerUser(server_database, "conflict@local", "Conflict User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client("localhost", 8080, "client_database_test4_LastWriteWinsOnServer");
    ASSERT_TRUE(client.login("conflict@local", "pw"));

    auto quest = client.create_quest("Initial", "", nullptr, nullptr);
    client.sync_journal();

    Sidequest::Server::Query client_id_query(client.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
    client_id_query.bind(1, "Initial");
    client_id_query.next_row();
    int mapped_id = client_id_query.int_value("id");

    SerialisableQuest updated_quest;
    updated_quest.id = mapped_id;
    updated_quest.title = "Initial";
    updated_quest.description = "";

    client.update_quest_title(updated_quest, "Older Update");
    std::this_thread::sleep_for(std::chrono::seconds(1));
    client.update_quest_title(updated_quest, "Newer Update");

    client.sync_journal();

    Sidequest::Server::Query q(server_database, "SELECT title FROM quest WHERE id = ?;");
    q.bind(1, mapped_id);
    q.next_row();

    EXPECT_EQ(q.text_value("title"), "Newer Update");
}

TEST_F(ClientServerSyncTest, CreateQuestWithParentIsSynced)
{
    auto user = new ServerUser(server_database, "parent@local", "Parent User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client("localhost", 8080, "client_database_test5_CreateQuestWithParentIsSynced");
    ASSERT_TRUE(client.login("parent@local", "pw"));

    auto parent = client.create_quest("Parent", "", nullptr, nullptr);
    client.sync_journal();

    Sidequest::Server::Query parent_query(client.database_for_test(), "SELECT * FROM quest WHERE title = ?;");
    parent_query.bind(1, "Parent");
    parent_query.next_row();
    SerialisableQuest parent_quest;
    parent_quest.id = parent_query.int_value("id");
    parent_quest.title = parent_query.text_value("title");
    parent_quest.description = parent_query.text_value("description");

    auto child = client.create_quest("Child", "", nullptr, nullptr, &parent_quest);
    client.sync_journal();

    Sidequest::Server::Query child_query(client.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
    child_query.bind(1, "Child");
    child_query.next_row();
    int child_id = child_query.int_value("id");

    Sidequest::Server::Query q(server_database, "SELECT parent FROM quest WHERE id = ?;");
    q.bind(1, child_id);
    q.next_row();
    EXPECT_EQ(q.int_value("parent"), parent_quest.id);
}

TEST_F(ClientServerSyncTest, NullDescriptionDoesNotCrash)
{
    auto user = new ServerUser(server_database, "null@local", "Null User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client("localhost", 8080, "client_database_test6_NullDescriptionDoesNotCrash");
    ASSERT_TRUE(client.login("null@local", "pw"));

    client.create_quest("Null Test","", nullptr, nullptr, nullptr);
    client.sync_journal();

    Sidequest::Server::Query q(server_database, "SELECT description FROM quest WHERE title = ?;");
    q.bind(1, "Null Test");
    q.next_row();

    EXPECT_TRUE(q.text_value("description").empty());
}

TEST_F(ClientServerSyncTest, UpdateWithoutCreateDoesNotInsert)
{
    auto user = new ServerUser(server_database, "ghost@local", "Ghost User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client("localhost", 8080, "client_database_test7_UpdateWithoutCreateDoesNotInsert");
    ASSERT_TRUE(client.login("ghost@local", "pw"));

    SerialisableQuest fake;
    fake.id = 999;
    fake.title = "Ghost";
    fake.description = "";

    client.update_quest_title(fake, "Still Ghost");
    client.sync_journal();

    Sidequest::Server::Query client_id_query(client.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
    client_id_query.bind(1, "Still Ghost");
    client_id_query.next_row();
    bool exists = client_id_query.has_rows();

    EXPECT_FALSE(exists);
}

TEST_F(ClientServerSyncTest, DeleteIsIdempotent)
{
    // Testdatenbank für diesen Test
    std::string db_path = "client_database_test_DeleteIsIdempotent";
    auto user = new ServerUser(server_database, "del@local", "Delete User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client("localhost", 8080, db_path);
    ASSERT_TRUE(client.login("del@local", "pw"));

    // Quest erstellen und synchronisieren
    auto quest = client.create_quest("ToDelete", "", nullptr, nullptr);
    client.sync_journal();

    // Nach dem Sync: ID aus Client-DB mappen
    int mapped_id;
    {
        Sidequest::Server::Query id_query(client.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
        id_query.bind(1, "ToDelete");
        id_query.next_row();
        mapped_id = id_query.int_value("id");
        quest->id = mapped_id;
    }

    // Löschen und erneut synchronisieren (Idempotenz-Test)
    client.delete_quest(*quest);
    client.sync_journal();
    client.sync_journal(); // zweiter Löschversuch

    // Überprüfen, ob is_deleted korrekt gesetzt ist
    {
        Sidequest::Server::Query q(client.database_for_test(), "SELECT is_deleted FROM quest WHERE id = ?;");
        q.bind(1, mapped_id);
        q.next_row();
        EXPECT_EQ(q.int_value("is_deleted"), 1);
    }
}

TEST_F(ClientServerSyncTest, UserCannotUpdateForeignQuest)
{
    auto user1 = new ServerUser(server_database, "u1@local", "User1", "pw");
    user1->create_on_database();
    delete user1;

    auto user2 = new ServerUser(server_database, "u2@local", "User2", "pw");
    user2->create_on_database();
    delete user2;

        ClientApplication client("localhost", 8080, "client1_database_test8_UserCannotUpdateForeignQuest");
    ASSERT_TRUE(client.login("u1@local", "pw"));

    auto quest = client.create_quest("Secret", "", nullptr, nullptr);
    client.sync_journal();

    Sidequest::Server::Query id_query(server_database, "SELECT id FROM quest WHERE title = ?;");
    id_query.bind(1, "Secret");
    id_query.next_row();
    int quest_id = id_query.int_value("id");

        ClientApplication client2("localhost", 8080, "client2_database_test8_UserCannotUpdateForeignQuest");
    ASSERT_TRUE(client2.login("u2@local", "pw"));

    SerialisableQuest foreign;
    foreign.id = quest_id;
    foreign.title = "Hack";
    foreign.description = "";

    client2.update_quest_title(foreign, "Hacked");
    client2.sync_journal();

    Sidequest::Server::Query q(server_database, "SELECT title FROM quest WHERE id = ?;");
    q.bind(1, quest_id);
    q.next_row();

    EXPECT_EQ(q.text_value("title"), "Secret");
}

TEST_F(ClientServerSyncTest, EmptyJournalSyncDoesNotCrash)
{
    auto user = new ServerUser(server_database, "empty@local", "Empty User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client("localhost", 8080, "client_database_test9_EmptyJournalSyncDoesNotCrash");
    ASSERT_TRUE(client.login("empty@local", "pw"));

    EXPECT_NO_THROW(client.sync_journal());
}

TEST_F(ClientServerSyncTest, TwoClientsPullSync)
{
    auto user = new ServerUser(server_database, "multi@local", "Multi User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client1("localhost", 8080, "client1_database_test10");
    ASSERT_TRUE(client1.login("multi@local", "pw"));
    auto quest1 = client1.create_quest("Client1 Quest", "", nullptr, nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(1));    

    client1.sync_journal();


    ClientApplication client2("localhost", 8080, "client2_database_test10");
    ASSERT_TRUE(client2.login("multi@local", "pw"));
    auto quest2 = client2.create_quest("Client2 Quest", "", nullptr, nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(1));    

    client2.sync_journal();

    std::this_thread::sleep_for(std::chrono::seconds(1));    
    

    client1.sync_journal();
    client2.sync_journal();

    std::set<std::string> expected_titles = { "Client1 Quest", "Client2 Quest" };

    std::set<std::string> titles1, titles2;
    Sidequest::Server::Query q1(client1.database_for_test(), "SELECT title FROM quest WHERE is_deleted = 0;");
    while (true) {
        q1.next_row();
        if (!q1.has_rows()) break;
        titles1.insert(q1.text_value("title"));
    }
    Sidequest::Server::Query q2(client2.database_for_test(), "SELECT title FROM quest WHERE is_deleted = 0;");
    while (true) {
        q2.next_row();
        if (!q2.has_rows()) break;
        titles2.insert(q2.text_value("title"));
    }
    EXPECT_EQ(titles1, expected_titles);
    EXPECT_EQ(titles2, expected_titles);
}


// Test: Zwei Clients, mehrere Quests, asynchrone Syncs, Konflikte und Pulls
TEST_F(ClientServerSyncTest, MultiClient_MultiQuest_AsyncSync)
{
    auto user = new ServerUser(server_database, "multi2@local", "Multi2 User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client1("localhost", 8080, "client1_database_test11_MultiClient_MultiQuest_AsyncSync");
    ClientApplication client2("localhost", 8080, "client2_database_test11_MultiClient_MultiQuest_AsyncSync");

    ASSERT_TRUE(client1.login("multi2@local", "pw"));
    ASSERT_TRUE(client2.login("multi2@local", "pw"));

    auto quest1 = client1.create_quest("C1-Quest1", "", nullptr, nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(1));
    auto quest2 = client1.create_quest("C1-Quest2", "", nullptr, nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(1));
    client1.sync_journal();



    auto quest3 = client2.create_quest("C2-Quest1", "", nullptr, nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(1));
    client2.sync_journal();



    // Die folgenden Blöcke aktualisieren die IDs der Quests nach dem Sync.
    // Wichtig: Die Query-Objekte werden jeweils in einem eigenen Block erzeugt,
    // damit der Destruktor direkt nach der Verwendung aufgerufen wird und keine
    // zwei offenen Statements auf derselben Datenbankverbindung existieren.
    // Das verhindert Fehler beim Binden von Parametern, wie sie bei SQLite auftreten können.
    {
        Sidequest::Server::Query q2(client1.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
        q2.bind(1, "C1-Quest2");
        q2.next_row();
        quest2->id = q2.int_value("id");
    }

    {
        Sidequest::Server::Query q1(client1.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
        q1.bind(1, "C1-Quest1");
        q1.next_row();
        quest1->id = q1.int_value("id");
    }

    Sidequest::Server::Query q3(client2.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
        q3.bind(1, "C2-Quest1");
        q3.next_row();
        quest3->id = q3.int_value("id");


    auto quest4 = client1.create_quest("C1-Quest3", "", nullptr, nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(1));

    client2.update_quest_title(*quest3, "C2-Quest1-Updated");
    std::this_thread::sleep_for(std::chrono::seconds(1));
    client2.update_quest_title(*quest1, "C1-Quest1-UpdatedByC2");
    std::this_thread::sleep_for(std::chrono::seconds(1));
    client2.sync_journal();
    std::this_thread::sleep_for(std::chrono::seconds(1));


    client1.sync_journal();

    client2.sync_journal();

    std::set<std::string> expected_titles = {
        "C1-Quest1-UpdatedByC2", "C1-Quest2", "C1-Quest3", "C2-Quest1-Updated"
    };

    std::set<std::string> titles1, titles2;
    Sidequest::Server::Query titles1_q(client1.database_for_test(), "SELECT title FROM quest WHERE is_deleted = 0;");
    while (true) {
        titles1_q.next_row();
        if (!titles1_q.has_rows()) break;
        titles1.insert(titles1_q.text_value("title"));
    }
    Sidequest::Server::Query titles2_q(client2.database_for_test(), "SELECT title FROM quest WHERE is_deleted = 0;");
    while (true) {
        titles2_q.next_row();
        if (!titles2_q.has_rows()) break;
        titles2.insert(titles2_q.text_value("title"));
    }
    EXPECT_EQ(titles1, expected_titles);
    EXPECT_EQ(titles2, expected_titles);
}


// Test: Zwei Clients, beide erstellen und löschen Quests, Sync in verschiedenen Reihenfolgen
TEST_F(ClientServerSyncTest, MultiClient_DeletesAndConflicts)
{
    auto user = new ServerUser(server_database, "delmulti@local", "DelMulti User", "pw");
    user->create_on_database();
    delete user;

    // Explizite Testdatenbank-Pfade für beide Clients
    std::string db_path1 = "client1_database_test_MultiClient_DeletesAndConflicts";
    std::string db_path2 = "client2_database_test_MultiClient_DeletesAndConflicts";
    ClientApplication client1("localhost", 8080, db_path1);
    ClientApplication client2("localhost", 8080, db_path2);

    ASSERT_TRUE(client1.login("delmulti@local", "pw"));
    ASSERT_TRUE(client2.login("delmulti@local", "pw"));

    // Quests erstellen und synchronisieren
    auto quest1 = client1.create_quest("DelQ1", "", nullptr, nullptr);
    client1.sync_journal();
    auto quest2 = client2.create_quest("DelQ2", "", nullptr, nullptr);
    client2.sync_journal();

    // Nach dem Sync: IDs aus Client-DB mappen
    {
        Sidequest::Server::Query q1(client1.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
        q1.bind(1, "DelQ1");
        q1.next_row();
        quest1->id = q1.int_value("id");
    }
    {
        Sidequest::Server::Query q2(client2.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
        q2.bind(1, "DelQ2");
        q2.next_row();
        quest2->id = q2.int_value("id");
    }

    // Löschen und synchronisieren
    client1.delete_quest(*quest1);
    client2.delete_quest(*quest2);
    client2.sync_journal();
    client1.sync_journal();

    // Beide Clients synchronisieren erneut, um alle Löschungen zu propagieren
    client2.sync_journal();
    client1.sync_journal();

    // Überprüfen, ob beide Quests als gelöscht markiert sind
    for (auto* c : {&client1, &client2}) {
        Sidequest::Server::Query q(c->database_for_test(), "SELECT COUNT(*) as cnt FROM quest WHERE is_deleted = 0;");
        q.next_row();
        int cnt = q.int_value("cnt");
        EXPECT_EQ(cnt, 0);
    }
    // Kommentar: Query-Objekte werden in eigenen Blöcken erzeugt, um mehrere offene Statements auf derselben Verbindung zu vermeiden.
}


// Test: Ein Client erstellt viele Quests, der andere synced nur teilweise
TEST_F(ClientServerSyncTest, ManyQuests_PartialSync)
{
    auto user = new ServerUser(server_database, "many@local", "Many User", "pw");
    user->create_on_database();
    delete user;

    ClientApplication client1("localhost", 8080, "client1_database_test12_ManyQuests_PartialSync");
    ClientApplication client2("localhost", 8080, "client2_database_test12_ManyQuests_PartialSync");

    ASSERT_TRUE(client1.login("many@local", "pw"));
    ASSERT_TRUE(client2.login("many@local", "pw"));

    std::vector<SerialisableQuest*> quests;
    for (int i = 0; i < 10; ++i) {
        quests.push_back(client1.create_quest("Q" + std::to_string(i), "", nullptr, nullptr));
    }
    client1.sync_journal();
    client2.sync_journal();

    // Nach dem Sync: IDs der Quests aus der Datenbank mappen
    // Wichtig: Query-Objekte in eigenen Blöcken erzeugen, damit keine zwei offenen Statements existieren
    std::vector<int> mapped_ids(10);
    for (int i = 0; i < 10; ++i) {
        {
            Sidequest::Server::Query q(client1.database_for_test(), "SELECT id FROM quest WHERE title = ?;");
            q.bind(1, "Q" + std::to_string(i));
            q.next_row();
            mapped_ids[i] = q.int_value("id");
        }
        quests[i]->id = mapped_ids[i];
    }

    for (int i = 0; i < 3; ++i) {
        client1.update_quest_title(*quests[i], "Q" + std::to_string(i) + "-updated");
    }
    client1.sync_journal();

    for (int i = 0; i < 3; ++i) {
        {
            Sidequest::Server::Query q(client2.database_for_test(), "SELECT title FROM quest WHERE id = ?;");
            q.bind(1, mapped_ids[i]);
            q.next_row();
            std::string found_title = q.has_rows() ? q.text_value("title") : "";
            EXPECT_EQ(found_title, "Q" + std::to_string(i));
        }
    }

    for (int i = 0; i < 3; ++i) {
        {
            Sidequest::Server::Query q(client1.database_for_test(), "SELECT title FROM quest WHERE id = ?;");
            q.bind(1, mapped_ids[i]);
            q.next_row();
            std::string found_title = q.has_rows() ? q.text_value("title") : "";
            EXPECT_EQ(found_title, "Q" + std::to_string(i) + "-updated");
        }
    }
}