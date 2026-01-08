#include "login_command.h"

#include <string>

#include "storage/database.h"
#include "model/server_user.h"

#include <json.hpp>
using json = nlohmann::json;

namespace Sidequest
{
	namespace Server
	{

		LoginCommand::LoginCommand(Database* database)
			: database(database)
		{
		}

		void LoginCommand::execute(const httplib::Request& request, httplib::Response& response)
		{
			try {
				auto json_body = json::parse(request.body);
				std::string email = json_body["email"];
				std::string password = json_body["password"];

				auto user = ServerUser::authenticate(database, email, password);
				if (user != nullptr) {
					json json_response;
					json_response["id"] = user->id;
					json_response["display_name"] = user->display_name;
					json_response["email"] = user->email;
					response.set_content(json_response.dump(), "text/plain");
					response.status = httplib::StatusCode::OK_200;
					delete user;
				} else {
					json json_error;
					json_error["error"] = "invalid credentials";
					response.set_content(json_error.dump(), "text/plain");
					response.status = httplib::StatusCode::Unauthorized_401;
				}
			} catch (const std::exception& e) {
				json json_error;
				json_error["error"] = "invalid request";
				response.set_content(json_error.dump(), "text/plain");
				response.status = httplib::StatusCode::BadRequest_400;
			}
		}

	}
}