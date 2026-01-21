#include <gtest/gtest.h>

#include <thread>
#include <chrono>

#include "storage/database.h"
#include "model/server_quest.h"

class CRUDTestsQuest : public ::testing::Test 
{
protected:
	Sidequest::Server::Database* database;

	CRUDTestsQuest()
	{
	}

	virtual ~CRUDTestsQuest() {
	}

	virtual void SetUp() {
		database = new Sidequest::Server::Database(":memory:");
		database->execute_sql_statement("CREATE TABLE quest(id INTEGER PRIMARY KEY AUTOINCREMENT, status TEXT, title TEXT, description TEXT, owner INTEGER, editor INTEGER, parent INTEGER, created_at INTEGER, updated_at INTEGER, is_deleted INTEGER);");
	}

	virtual void TearDown() {
		delete database;
	}
};

using namespace Sidequest::Server;

TEST_F(CRUDTestsQuest, CRUD_QUEST_CREATE)
{
	auto quest = new ServerQuest( database, ServerQuest::Status::initial, "Example Todo", "", nullptr, nullptr, nullptr );
	quest->create_on_database();
	auto id = quest->id;
	delete(quest);

	auto quest2 = new ServerQuest(database);
	quest2->read_on_database(id);

	EXPECT_EQ(quest2->status, ServerQuest::Status::initial);
	EXPECT_EQ(quest2->title, "Example Todo");
	EXPECT_EQ(quest2->owner_id, std::nullopt);
	delete(quest2);
}

TEST_F(CRUDTestsQuest, CRUD_QUEST_READ)
{
	auto quest = new ServerQuest(database, ServerQuest::Status::initial, "Example Todo", "", nullptr, nullptr, nullptr);
	quest->create_on_database();
	auto id = quest->id;
	delete(quest);

	auto quest2 = new ServerQuest(database);
	quest2->read_on_database(id);

	EXPECT_EQ(quest2->title, "Example Todo");
	EXPECT_EQ(quest2->description, "");
	EXPECT_EQ(quest2->status, ServerQuest::Status::initial);
	EXPECT_EQ(quest2->owner, nullptr);
	EXPECT_EQ(quest2->owner_id, std::nullopt);
	EXPECT_EQ(quest2->editor, nullptr);
	EXPECT_EQ(quest2->editor_id, std::nullopt);
	EXPECT_EQ(quest2->parent, nullptr);
	EXPECT_EQ(quest2->parent_id, std::nullopt);
	
	delete(quest2);
}

TEST_F(CRUDTestsQuest, CRUD_QUEST_UPDATE)
{
    auto quest = new ServerQuest(
        database,
        ServerQuest::Status::initial,
        "Example Todo",
        "",
        nullptr,
        nullptr,
        nullptr
    );

    quest->create_on_database();
    auto id = quest->id;

    quest->set_title("Changed Quest Title");
    quest->set_status(ServerQuest::Status::done);

    quest->update_on_database();
    delete quest;

    auto quest2 = new ServerQuest(database);
    quest2->read_on_database(id);

    EXPECT_EQ(quest2->title, "Changed Quest Title");
    EXPECT_EQ(quest2->status, ServerQuest::Status::done);

    delete quest2;
}

TEST_F(CRUDTestsQuest, CRUD_QUEST_DELETE)
{
	auto quest = new ServerQuest(database, ServerQuest::Status::initial, "Example Todo", "", nullptr, nullptr, nullptr);
	quest->create_on_database();
	auto id = quest->id;
	delete(quest);

	auto quest2 = new ServerQuest(database, id);
	quest2->delete_on_database();
	delete quest2;

	auto quest3 = new ServerQuest(database);
	quest3->read_on_database(id);

	EXPECT_TRUE(quest3->is_deleted);
	delete quest3;

}

TEST_F(CRUDTestsQuest, QUEST_TIMESTAMPS_ON_CREATE)
{
    auto quest = new ServerQuest(
        database,
        ServerQuest::Status::initial,
        "Timestamp Test",
        "",
        nullptr,
        nullptr,
        nullptr
    );

    quest->create_on_database();

    EXPECT_GT(quest->created_at, 0);
    EXPECT_GT(quest->updated_at, 0);
    EXPECT_EQ(quest->created_at, quest->updated_at);

    delete quest;
}

TEST_F(CRUDTestsQuest, QUEST_UPDATED_AT_CHANGES_ON_UPDATE)
{
    auto quest = new ServerQuest(
        database,
        ServerQuest::Status::initial,
        "Timestamp Update Test",
        "",
        nullptr,
        nullptr,
        nullptr
    );

    quest->create_on_database();
    auto created_at = quest->created_at;

    std::this_thread::sleep_for(std::chrono::seconds(1));

    quest->set_title("Updated Title");
    quest->update_on_database();

    EXPECT_GT(quest->updated_at, created_at);

    delete quest;
}

TEST_F(CRUDTestsQuest, QUEST_TIMESTAMPS_PERSISTED_IN_DB)
{
    auto quest = new ServerQuest(
        database,
        ServerQuest::Status::initial,
        "Timestamp Persist Test",
        "",
        nullptr,
        nullptr,
        nullptr
    );

    quest->create_on_database();
    auto id = quest->id;
    auto created_at = quest->created_at;
    auto updated_at = quest->updated_at;

    delete quest;

    auto quest2 = new ServerQuest(database);
    quest2->read_on_database(id);

    EXPECT_EQ(quest2->created_at, created_at);
    EXPECT_EQ(quest2->updated_at, updated_at);

    delete quest2;
}

TEST_F(CRUDTestsQuest, QUEST_UPDATED_AT_CHANGES_ON_DELETE)
{
    auto quest = new ServerQuest(
        database,
        ServerQuest::Status::initial,
        "Timestamp Delete Test",
        "",
        nullptr,
        nullptr,
        nullptr
    );

    quest->create_on_database();
    auto old_updated_at = quest->updated_at;

    std::this_thread::sleep_for(std::chrono::seconds(1));

    quest->delete_on_database();

    EXPECT_TRUE(quest->is_deleted);
    EXPECT_GT(quest->updated_at, old_updated_at);

    delete quest;
}

TEST_F(CRUDTestsQuest, CRUD_QUEST_UPDATED_AT_CHANGES_ON_UPDATE)
{
    auto quest = new ServerQuest(
        database,
        ServerQuest::Status::initial,
        "Timestamp Test",
        "",
        nullptr,
        nullptr,
        nullptr
    );

    quest->create_on_database();
    auto id = quest->id;

    time_t created_at = quest->created_at;
    time_t updated_at_before = quest->updated_at;

    // sicherstellen, dass Zeit vergeht
    std::this_thread::sleep_for(std::chrono::seconds(1));

    quest->set_title("Updated Title");
    quest->update_on_database();
    delete quest;

    auto quest2 = new ServerQuest(database);
    quest2->read_on_database(id);

    EXPECT_EQ(quest2->created_at, created_at);
    EXPECT_GT(quest2->updated_at, updated_at_before);

    delete quest2;
}

