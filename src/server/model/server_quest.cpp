#include "server_quest.h"

#include "storage/database.h"
#include "server_user.h"

namespace Sidequest 
{
	namespace Server 
	{

		ServerQuest::ServerQuest(Database* database)
			: Persistable(database)
			, SerialisableQuest()
		{
		}

		ServerQuest::ServerQuest(Database* database, Id id)
			: Persistable(database)
			, SerialisableQuest(id)
		{
		}

		ServerQuest::ServerQuest(Database* database, Status status, std::string title, std::string description, ServerUser* owner, ServerUser* editor, Quest* parent)
			: Persistable(database)
			, SerialisableQuest( status, title, description, owner, editor, parent )
		{
		}

		ServerQuest::~ServerQuest()
		{
		}

		void ServerQuest::create_on_database()
		{
    		auto query = Query(
        		database,
        		"INSERT INTO quest(title, description, status, owner, editor, parent, created_at, updated_at, is_deleted) "
        		"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);"
    		);

    		bind_all_parameters(query);
    		query.bind(7, created_at);
    		query.bind(8, updated_at);
    		query.bind(9, is_deleted ? 1 : 0);
			query.next_row();
			
			if (!query.is_done())
				throw UnableToCreateObjectException(title);

			id = query.last_insert_rowid();
		}

		void ServerQuest::read_on_database(Id id)
		{
			auto query = Query(
			    database,
			    "SELECT id, title, description, status, owner, editor, parent, created_at, updated_at, is_deleted "
			    "FROM quest WHERE id=?;"
			);
			
			query.bind(1, id);
			query.next_row();
			if (!query.has_rows())
				throw UnableToReadObjectException("quest: " + std::to_string(id) );
			read_from_query(query);
		}

		void ServerQuest::update_on_database()
		{
		    updated_at = std::time(nullptr);
		
		    auto query = Query(
		        database,
		        "UPDATE quest SET "
		        "title=?, description=?, status=?, owner=?, editor=?, parent=?, updated_at=?, is_deleted=? "
		        "WHERE id=?;"
		    );
		
		    bind_all_parameters(query);
		    query.bind(7, updated_at);
		    query.bind(8, is_deleted ? 1 : 0);
		    query.bind(9, id);
		
		    query.next_row();
		    if (!query.is_done())
		        throw UnableToUpdateObjectException(title);
		}
		
		// Soft delete: set is_deleted to true
		void ServerQuest::delete_on_database()
		{
    		is_deleted = true;
    		update_on_database();
		}

		/* ------- Old Delete Function -------

		void ServerQuest::delete_on_database()
		{
			auto query = Query(database, "DELETE FROM quest WHERE id=?;");
			query.bind(1, id);
			query.next_row();
			if (!query.is_done())
				throw UnableToDeleteObjectException( "quest: " + std::to_string(id) );
		}
		*/

		std::string ServerQuest::class_id()
		{
			return "quest";
		}
		
		// Used for these two queries:
		// "UPDATE quest set title=?, description=?, status=?, owner=?, editor=?, parent=? WHERE id=?;"
		// "INSERT INTO quest(title, description, status, owner, editor, parent ) VALUES (?, ?, ?, ?, ?, ?);"
		void ServerQuest::bind_all_parameters(Query& query)
		{
			query.bind(1, title);
			query.bind(2, description);
			query.bind(3, status_to_string(status));
			if (owner_id.has_value())
				query.bind(4, owner_id.value());
			else
				query.bind_null(4);

			if (editor_id.has_value())
				query.bind(5, editor_id.value());
			else
				query.bind_null(5);

			if (parent_id.has_value())
				query.bind(6, parent_id.value());
			else
				query.bind_null(6);

		}

		void ServerQuest::read_from_query(Query& query)
		{
			id = query.int_value("id");
			title = query.text_value("title");
			description = query.text_value("description");
			std::string status_string = query.text_value("status");
			status = Quest::string_to_status(status_string);
			owner_id = query.optional_int_value("owner");
			editor_id = query.optional_int_value("editor");
			parent_id = query.optional_int_value("parent");


			created_at = query.int_value("created_at");
			updated_at = query.int_value("updated_at");
			is_deleted = query.int_value("is_deleted") != 0;
		}
	}
}