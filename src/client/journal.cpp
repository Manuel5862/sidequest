#include "journal.h"
#include "journal_entry.h"
#include "storage/query.h"
#include <vector>
#include <ctime>


journal::journal(int user_id, Sidequest::Server::Database* db)
    : user_id(user_id), database(db) {}

    
void journal::add_entry(const journalEntry& entry)
{
    Sidequest::Server::Query q(
        database,
        "INSERT INTO journal_entry "
        "(user_id, operation, quest_id, quest_data_json, timestamp, synced) "
        "VALUES (?, ?, ?, ?, ?, ?);"
    );

    q.bind(1, user_id);
    q.bind(2, operation_to_string(entry.operation));
    q.bind(3, entry.quest_id);
    q.bind(4, entry.quest_data_json);
    q.bind(5, entry.timestamp);
    q.bind(6, 0); // not synced

    q.next_row();
}

std::vector<journalEntry> journal::get_unsynced_entries()
{
    Sidequest::Server::Query q(
        database,
        "SELECT * FROM journal_entry WHERE synced = 0 AND user_id = ?;"
    );
    q.bind(1, user_id);

    std::vector<journalEntry> result;

    q.next_row();
    while(q.has_rows()) {
        journalEntry e;
        e.id = q.int_value("id");
        e.quest_id = q.int_value("quest_id");
        e.timestamp = q.int_value("timestamp");
        e.quest_data_json = q.text_value("quest_data_json");
        e.operation = string_to_operation(q.text_value("operation"));
        e.synced = false;

        result.push_back(e);
        q.next_row();
    }

    return result;
}

void journal::mark_synced(const journalEntry& entry) {
    Sidequest::Server::Query q(
        database,
        "UPDATE journal_entry SET synced = 1 WHERE id = ?;"
    );
    q.bind(1, entry.id);
    q.next_row();
}
