/*
 * GoogleMessages Plugin for libpurple/Pidgin
 * Copyright (c) 2025 Eion Robb
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "libgooglemessages.h"
#include "googlemessages_proto.h"
#include "glibcompat.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <glib.h>
#include <json-glib/json-glib.h>

#include <purple.h>

#include "http.h"
#include "purplecompat.h"
#include "request.h"

/*****************************************************************************/

gboolean
googlemessages_is_valid_id(const gchar *id)
{
	// Google Messages participant IDs are usually numeric or alphanumeric
	return id && *id;
}

void
googlemessages_set_idle(PurpleConnection *pc, int time)
{
	GoogleMessagesAccount *gma;
	
	gma = purple_connection_get_protocol_data(pc);
	
	gma->idle_time = time;
	// Could send presence update here
}

static GList *
googlemessages_add_account_options(GList *account_options)
{
	PurpleAccountOption *option;
	
	option = purple_account_option_bool_new(N_("Use QR Code Login (recommended)"), "use_qr_login", TRUE);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("Device ID (leave empty for auto-generation)"), "device_id", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("Session ID"), "session_id", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("Auth Token (leave empty to use QR login)"), "auth_token", NULL);
	account_options = g_list_append(account_options, option);
	
	// Google account cookies for cookie-based authentication
	option = purple_account_option_string_new(N_("SID Cookie"), "cookie_sid", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("HSID Cookie"), "cookie_hsid", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("SSID Cookie"), "cookie_ssid", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("OSID Cookie"), "cookie_osid", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("APISID Cookie"), "cookie_apisid", NULL);
	account_options = g_list_append(account_options, option);
		option = purple_account_option_string_new(N_("SAPISID Cookie"), "cookie_sapisid", NULL);
	account_options = g_list_append(account_options, option);
	
	option = purple_account_option_string_new(N_("1PSIDTS Cookie (optional)"), "cookie_1psidts", NULL);
	account_options = g_list_append(account_options, option);
	
	return account_options;
}

void
googlemessages_buddy_free(PurpleBuddy *buddy)
{
	GoogleMessagesBuddy *gmbuddy = purple_buddy_get_protocol_data(buddy);
	
	if (gmbuddy == NULL) {
		return;
	}
	
	g_free(gmbuddy->participant_id);
	g_free(gmbuddy->name);
	g_free(gmbuddy->phone_number);
	g_free(gmbuddy->avatar_url);
	g_free(gmbuddy);
}

void
googlemessages_set_auth_headers(GoogleMessagesAccount *gma, PurpleHttpRequest *request)
{
	const gchar *origin = "https://messages.google.com";
	purple_http_request_header_set(request, "User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36");
	purple_http_request_header_set(request, "X-Goog-Api-Key", "AIzaSyCA4RsOZUFrm9whhtGosPlJLmVPnfSHKz8");
	purple_http_request_header_set(request, "Origin", origin);

	// Set Google cookies if available
	const gchar *sapisid = purple_account_get_string(gma->account, "cookie_sapisid", NULL);
	if (sapisid && *sapisid) {
		// Calculate SAPISID hash for Authorization header (similar to mautrix-gmessages)
		gchar *timestamp = g_strdup_printf("%ld", time(NULL));
		gchar *hash_input = g_strdup_printf("%s %s %s", timestamp, sapisid, origin);
		
		GChecksum *checksum = g_checksum_new(G_CHECKSUM_SHA1);
		g_checksum_update(checksum, (const guchar *)hash_input, -1);
		const gchar *hash = g_checksum_get_string(checksum);
		
		gchar *auth_header = g_strdup_printf("SAPISIDHASH %s_%s", timestamp, hash);
		purple_http_request_header_set(request, "Authorization", auth_header);
		
		g_free(timestamp);
		g_free(hash_input);
		g_free(auth_header);
		g_checksum_free(checksum);
				// Set cookie headers
		const gchar *sid = purple_account_get_string(gma->account, "cookie_sid", NULL);
		const gchar *hsid = purple_account_get_string(gma->account, "cookie_hsid", NULL);
		const gchar *ssid = purple_account_get_string(gma->account, "cookie_ssid", NULL);
		const gchar *osid = purple_account_get_string(gma->account, "cookie_osid", NULL);
		const gchar *apisid = purple_account_get_string(gma->account, "cookie_apisid", NULL);
		const gchar *psidts = purple_account_get_string(gma->account, "cookie_1psidts", NULL);
		
		GString *cookie_header = g_string_new("");
		if (sid && *sid) {
			g_string_append_printf(cookie_header, "SID=%s; ", sid);
		}
		if (hsid && *hsid) {
			g_string_append_printf(cookie_header, "HSID=%s; ", hsid);
		}
		if (ssid && *ssid) {
			g_string_append_printf(cookie_header, "SSID=%s; ", ssid);
		}
		if (osid && *osid) {
			g_string_append_printf(cookie_header, "OSID=%s; ", osid);
		}
		if (apisid && *apisid) {
			g_string_append_printf(cookie_header, "APISID=%s; ", apisid);
		}
		if (psidts && *psidts) {
			g_string_append_printf(cookie_header, "__Secure-1PSIDTS=%s; ", psidts);
		}
		g_string_append_printf(cookie_header, "SAPISID=%s", sapisid);
		
		purple_http_request_header_set(request, "Cookie", cookie_header->str);
		g_string_free(cookie_header, TRUE);
	}
	
	if (gma->auth_token && *gma->auth_token) {
		gchar *auth_header = g_strdup_printf("Bearer %s", gma->auth_token);
		purple_http_request_header_set(request, "Authorization", auth_header);
		g_free(auth_header);
	}
}

PurpleHttpConnection *
googlemessages_api_request(GoogleMessagesAccount *gma, const gchar *endpoint, const gchar *postdata, PurpleHttpCallback callback, gpointer user_data)
{
	PurpleHttpRequest *request;
	PurpleHttpConnection *connection;
	gchar *url;
	
	url = g_strdup_printf("%s%s", GOOGLEMESSAGES_API_BASE_URL, endpoint);
	
	request = purple_http_request_new(url);
	purple_http_request_set_keepalive_pool(request, gma->api_keepalive_pool);
	
	if (postdata) {
		purple_http_request_set_method(request, "POST");
		purple_http_request_set_contents(request, postdata, -1);
	}
	
	googlemessages_set_auth_headers(gma, request);
	
	connection = purple_http_request(gma->pc, request, callback, user_data);
	purple_http_request_unref(request);
	g_free(url);
	
	return connection;
}

static void
googlemessages_get_contacts_cb(PurpleHttpConnection *http_conn, PurpleHttpResponse *response, gpointer user_data)
{
	GoogleMessagesAccount *gma = user_data;
	JsonParser *parser;
	JsonNode *root;
	JsonObject *obj;
	JsonArray *contacts_array;
	GError *error = NULL;
	const gchar *data;
	gsize len;
	
	if (!purple_http_response_is_successful(response)) {
		purple_debug_error("googlemessages", "Failed to get contacts: %s\n", 
			purple_http_response_get_error(response));
		return;
	}
	
	data = purple_http_response_get_data(response, &len);
	
	parser = json_parser_new();
	if (!json_parser_load_from_data(parser, data, len, &error)) {
		purple_debug_error("googlemessages", "Failed to parse contacts response: %s\n", error->message);
		g_error_free(error);
		g_object_unref(parser);
		return;
	}
	
	root = json_parser_get_root(parser);
	if (!JSON_NODE_HOLDS_OBJECT(root)) {
		g_object_unref(parser);
		return;
	}
	
	obj = json_node_get_object(root);
	if (json_object_has_member(obj, "contacts")) {
	contacts_array = json_object_get_array_member(obj, "contacts");
		
		guint i;
		for (i = 0; i < json_array_get_length(contacts_array); i++) {
			JsonObject *contact_obj = json_array_get_object_element(contacts_array, i);
			GoogleMessagesContact *contact = googlemessages_parse_contact(contact_obj);
			
			if (contact && contact->participant_id) {
				googlemessages_process_contact(gma, contact->participant_id, 
					contact->name, contact->phone_number);
				googlemessages_contact_free(contact);
			}
		}
	}
	
	g_object_unref(parser);
}

void
googlemessages_get_contacts(GoogleMessagesAccount *gma)
{
	JsonObject *request = googlemessages_create_list_contacts_request();
	googlemessages_send_request(gma, GM_ACTION_LIST_CONTACTS, request, 
		googlemessages_get_contacts_cb, gma);	json_object_unref(request);
}

// Protobuf-based contact and conversation fetching
void
googlemessages_get_contacts_pb(GoogleMessagesAccount *gma)
{
	Googlemessages__ListContactsRequest *request = googlemessages_create_list_contacts_request_pb();
	googlemessages_send_request_pblite(gma, GM_ACTION_LIST_CONTACTS, (ProtobufCMessage *)request, 
		googlemessages_get_contacts_pb_cb, gma);
	googlemessages_free_list_contacts_request_pb(request);
}

void
googlemessages_get_conversations_pb(GoogleMessagesAccount *gma, gint64 count)
{
	Googlemessages__ListConversationsRequest *request = googlemessages_create_list_conversations_request_pb(count);
	googlemessages_send_request_pblite(gma, GM_ACTION_LIST_CONVERSATIONS, (ProtobufCMessage *)request, 
		googlemessages_get_conversations_pb_cb, gma);
	googlemessages_free_list_conversations_request_pb(request);
}

void
googlemessages_process_contact(GoogleMessagesAccount *gma, const gchar *participant_id, const gchar *name, const gchar *phone_number)
{
	PurpleBuddy *buddy;
	GoogleMessagesBuddy *gmbuddy;
	
	if (!participant_id) {
		return;
	}
	
	buddy = purple_blist_find_buddy(gma->account, participant_id);
	if (!buddy) {
		buddy = purple_buddy_new(gma->account, participant_id, name);
		purple_blist_add_buddy(buddy, NULL, NULL, NULL);
	}
	
	gmbuddy = g_new0(GoogleMessagesBuddy, 1);
	gmbuddy->buddy = buddy;
	gmbuddy->participant_id = g_strdup(participant_id);
	gmbuddy->name = g_strdup(name);
	gmbuddy->phone_number = g_strdup(phone_number);
	gmbuddy->is_self = FALSE;
	
	purple_buddy_set_protocol_data(buddy, gmbuddy);
	
	// Set buddy as online by default
	purple_protocol_got_user_status(gma->account, participant_id, "available", NULL);
}

static void
googlemessages_send_message_cb(PurpleHttpConnection *http_conn, PurpleHttpResponse *response, gpointer user_data)
{
	if (!purple_http_response_is_successful(response)) {
		purple_debug_error("googlemessages", "Failed to send message: %s\n", 
			purple_http_response_get_error(response));
	}
}

int
googlemessages_send_im(PurpleConnection *pc, const char *who, const char *message, PurpleMessageFlags flags)
{
	GoogleMessagesAccount *gma = purple_connection_get_protocol_data(pc);
	JsonObject *request;
	gchar *tmp_id;
	
	// Generate a temporary message ID
	tmp_id = g_strdup_printf("tmp_%ld_%d", time(NULL), g_random_int_range(1000, 9999));
	
	// Create message request using protocol layer
	request = googlemessages_create_send_message_request(who, message, tmp_id);
	
	// Send the message
	googlemessages_send_request(gma, GM_ACTION_SEND_MESSAGE, request, 
		googlemessages_send_message_cb, NULL);
	
	// Store sent message ID
	g_hash_table_insert(gma->sent_message_ids, g_strdup(tmp_id), GINT_TO_POINTER(time(NULL)));
	
	json_object_unref(request);
	g_free(tmp_id);
		return 1;
}

int
googlemessages_send_im_pb(PurpleConnection *pc, const char *who, const char *message, PurpleMessageFlags flags)
{
	GoogleMessagesAccount *gma = purple_connection_get_protocol_data(pc);
	Googlemessages__SendMessageRequest *request;
	gchar *tmp_id;
	
	// Generate a temporary message ID
	tmp_id = g_strdup_printf("tmp_%ld_%d", time(NULL), g_random_int_range(1000, 9999));
	
	// Create message request using protobuf protocol layer
	request = googlemessages_create_send_message_request_pb(who, message, tmp_id);
	
	// Send the message using pblite
	googlemessages_send_request_pblite(gma, GM_ACTION_SEND_MESSAGE, (ProtobufCMessage *)request, 
		googlemessages_send_message_pb_cb, NULL);
	
	// Store sent message ID
	g_hash_table_insert(gma->sent_message_ids, g_strdup(tmp_id), GINT_TO_POINTER(time(NULL)));
	
	googlemessages_free_send_message_request_pb(request);
	g_free(tmp_id);
	
	return 1;
}

unsigned int
googlemessages_send_typing(PurpleConnection *pc, const char *name, PurpleIMTypingState state)
{
	// Google Messages typing indicators could be implemented here
	return 0;
}

static void
googlemessages_longpoll_cb(PurpleHttpConnection *http_conn, PurpleHttpResponse *response, gpointer user_data)
{
	GoogleMessagesAccount *gma = user_data;
	const gchar *data;
	gsize len;

    if (!PURPLE_IS_CONNECTION(gma->pc)) {
        return; // Connection might have been closed
    }
	
	gma->longpoll_connection = NULL;
	
	if (!purple_http_response_is_successful(response)) {
		purple_debug_error("googlemessages", "Long poll failed: %s\n", 
			purple_http_response_get_error(response));
		// Restart long polling after a delay
		g_timeout_add_seconds(5, (GSourceFunc)googlemessages_start_longpoll, gma);
		return;
	}
	
	data = purple_http_response_get_data(response, &len);
	if (data && len > 0) {
		googlemessages_process_longpoll_data(gma, data, len);
	}
	
	// Restart long polling
	googlemessages_start_longpoll(gma);
}

void
googlemessages_start_longpoll(GoogleMessagesAccount *gma)
{
	PurpleHttpRequest *request;
	gchar *url;
	
	if (gma->longpoll_connection) {
		return; // Already polling
	}
	
	// Select URL based on authentication type (like mautrix-gmessages)
	const gchar *sapisid = purple_account_get_string(gma->account, "cookie_sapisid", NULL);
	gboolean has_cookies = (sapisid && *sapisid);
	
	if (has_cookies) {
		// Use Google variant for cookie-based auth
		url = g_strdup_printf("%s%s/ReceiveMessages", GOOGLEMESSAGES_API_BASE_URL_GOOGLE, GOOGLEMESSAGES_MESSAGING_BASE);
	} else {
		// Use regular variant for token-based auth
		url = g_strdup_printf("%s%s/ReceiveMessages", GOOGLEMESSAGES_API_BASE_URL, GOOGLEMESSAGES_MESSAGING_BASE);
	}
	
	request = purple_http_request_new(url);
	purple_http_request_set_method(request, "POST");
	purple_http_request_set_keepalive_pool(request, gma->longpoll_keepalive_pool);
	purple_http_request_set_timeout(request, -1); // No timeout for long polling
	
	googlemessages_set_auth_headers(gma, request);
	
	gma->longpoll_connection = purple_http_request(gma->pc, request, googlemessages_longpoll_cb, gma);
	purple_http_request_unref(request);
	g_free(url);
}

void
googlemessages_process_longpoll_data(GoogleMessagesAccount *gma, const gchar *data, gsize len)
{
	JsonParser *parser;
	JsonNode *root;
	JsonObject *obj;
	GError *error = NULL;
	
	purple_debug_info("googlemessages", "Processing longpoll data (%" G_GSIZE_FORMAT " bytes)\n", len);
	
	parser = json_parser_new();
	if (!json_parser_load_from_data(parser, data, len, &error)) {
		purple_debug_error("googlemessages", "Failed to parse longpoll data: %s\n", error->message);
		g_error_free(error);
		g_object_unref(parser);
		return;
	}
	
	root = json_parser_get_root(parser);
	if (!JSON_NODE_HOLDS_OBJECT(root)) {
		g_object_unref(parser);
		return;
	}
	
	obj = json_node_get_object(root);
	
	// Handle different types of events
	if (json_object_has_member(obj, "eventType")) {
		const gchar *event_type = json_object_get_string_member(obj, "eventType");
		purple_debug_info("googlemessages", "Processing event type: %s\n", event_type);
		
		if (g_strcmp0(event_type, "MESSAGE_EVENT") == 0) {
			googlemessages_handle_message_event(gma, obj);
		} else if (g_strcmp0(event_type, "CONVERSATION_EVENT") == 0) {
			googlemessages_handle_conversation_event(gma, obj);
		} else if (g_strcmp0(event_type, "USER_ALERT_EVENT") == 0) {
			googlemessages_handle_user_alert_event(gma, obj);
		} else if (g_strcmp0(event_type, "TYPING_EVENT") == 0) {
			googlemessages_handle_typing_event(gma, obj);
		} else if (g_strcmp0(event_type, "SETTINGS_EVENT") == 0) {
			googlemessages_handle_settings_event(gma, obj);
		} else {
			purple_debug_info("googlemessages", "Unknown event type: %s\n", event_type);
		}
	} else {
		// Fallback to original message processing
		googlemessages_process_messages_from_longpoll(gma, obj);
	}
	
	g_object_unref(parser);
}

void
googlemessages_handle_message_event(GoogleMessagesAccount *gma, JsonObject *event_data)
{
	const gchar *conversation_id;
	const gchar *participant_id;
	const gchar *message_id;
	const gchar *tmp_id;
	gint64 timestamp;
	gint64 message_type;
	gboolean is_old;
	
	purple_debug_info("googlemessages", "Handling message event\n");
	
	// Extract message event data
	conversation_id = json_object_has_member(event_data, "conversationID") ?
		json_object_get_string_member(event_data, "conversationID") : NULL;
	participant_id = json_object_has_member(event_data, "participantID") ?
		json_object_get_string_member(event_data, "participantID") : NULL;
	message_id = json_object_has_member(event_data, "messageID") ?
		json_object_get_string_member(event_data, "messageID") : NULL;
	tmp_id = json_object_has_member(event_data, "tmpID") ?
		json_object_get_string_member(event_data, "tmpID") : NULL;
	timestamp = json_object_has_member(event_data, "timestamp") ?
		json_object_get_int_member(event_data, "timestamp") : 0;
	message_type = json_object_has_member(event_data, "type") ?
		json_object_get_int_member(event_data, "type") : 0;
	is_old = json_object_has_member(event_data, "isOld") ?
		json_object_get_boolean_member(event_data, "isOld") : FALSE;
		purple_debug_info("googlemessages", 
		"Message event: conv=%s, participant=%s, msg_id=%s, tmp_id=%s, ts=%" G_GINT64_FORMAT ", type=%" G_GINT64_FORMAT ", old=%s\n",
		conversation_id ? conversation_id : "NULL",
		participant_id ? participant_id : "NULL", 
		message_id ? message_id : "NULL",
		tmp_id ? tmp_id : "NULL",
		timestamp, message_type, is_old ? "true" : "false");
	
	// Skip processing old messages during initial sync to avoid spam
	if (is_old) {
		purple_debug_info("googlemessages", "Skipping old message %s\n", message_id ? message_id : "unknown");
		return;
	}
	
	// Check for message status updates
	if (json_object_has_member(event_data, "messageStatus")) {
		JsonObject *status = json_object_get_object_member(event_data, "messageStatus");
		googlemessages_handle_message_status_update(gma, message_id, status);
	}
	
	// Process the actual message content
	if (json_object_has_member(event_data, "messageInfo")) {
		JsonArray *message_info = json_object_get_array_member(event_data, "messageInfo");
		googlemessages_process_message_info(gma, conversation_id, participant_id, message_id, 
			timestamp, message_info);
	}
}

void
googlemessages_handle_conversation_event(GoogleMessagesAccount *gma, JsonObject *event_data)
{
	purple_debug_info("googlemessages", "Handling conversation event\n");
	
	// Process conversation updates (new conversations, participant changes, etc.)
	if (json_object_has_member(event_data, "conversation")) {
		JsonObject *conv = json_object_get_object_member(event_data, "conversation");
		googlemessages_process_conversation(gma, conv, "event");
	}
}

void
googlemessages_handle_user_alert_event(GoogleMessagesAccount *gma, JsonObject *event_data)
{
	const gchar *alert_type;
	const gchar *alert_message;
	
	alert_type = json_object_has_member(event_data, "alertType") ?
		json_object_get_string_member(event_data, "alertType") : "unknown";
	alert_message = json_object_has_member(event_data, "message") ?
		json_object_get_string_member(event_data, "message") : "No message";
	
	purple_debug_info("googlemessages", "User alert (%s): %s\n", alert_type, alert_message);
	
	// Show user alerts as system messages
	purple_notify_message(gma->pc, PURPLE_NOTIFY_MSG_INFO, "Google Messages", 
		alert_type, alert_message, NULL, NULL);
}

void
googlemessages_handle_typing_event(GoogleMessagesAccount *gma, JsonObject *event_data)
{
	const gchar *conversation_id;
	const gchar *participant_id;
	gboolean is_typing;
	
	conversation_id = json_object_has_member(event_data, "conversationID") ?
		json_object_get_string_member(event_data, "conversationID") : NULL;
	participant_id = json_object_has_member(event_data, "participantID") ?
		json_object_get_string_member(event_data, "participantID") : NULL;
	is_typing = json_object_has_member(event_data, "isTyping") ?
		json_object_get_boolean_member(event_data, "isTyping") : FALSE;
	
	if (conversation_id && participant_id) {
		purple_debug_info("googlemessages", "Typing event: %s in %s (%s)\n",
			participant_id, conversation_id, is_typing ? "typing" : "stopped");
		
		// Send typing notification to Purple
		purple_serv_got_typing(gma->pc, participant_id, 30, 
			is_typing ? PURPLE_IM_TYPING : PURPLE_IM_NOT_TYPING);
	}
}

void
googlemessages_handle_settings_event(GoogleMessagesAccount *gma, JsonObject *event_data)
{	purple_debug_info("googlemessages", "Handling settings event\n");
	
	// Process settings updates (notification preferences, etc.)
	if (json_object_has_member(event_data, "settings")) {
		JsonObject *settings = json_object_get_object_member(event_data, "settings");
		// TODO: Process specific settings
		purple_debug_info("googlemessages", "Settings updated\n");
		(void)settings; // Avoid unused variable warning
	}
}

void
googlemessages_handle_message_status_update(GoogleMessagesAccount *gma, const gchar *message_id, JsonObject *status)
{
	const gchar *status_str;
	gint64 status_code;
	
	if (!message_id || !status) {
		return;
	}
	
	status_str = json_object_has_member(status, "status") ?
		json_object_get_string_member(status, "status") : "unknown";
	status_code = json_object_has_member(status, "statusCode") ?
		json_object_get_int_member(status, "statusCode") : 0;
		purple_debug_info("googlemessages", "Message %s status: %s (code: %" G_GINT64_FORMAT ")\n",
		message_id, status_str, status_code);
	
	// Handle different status types
	if (g_strcmp0(status_str, "DELIVERED") == 0) {
		// Message was delivered
		purple_debug_info("googlemessages", "Message %s delivered\n", message_id);
	} else if (g_strcmp0(status_str, "READ") == 0) {
		// Message was read
		purple_debug_info("googlemessages", "Message %s read\n", message_id);
	} else if (g_strcmp0(status_str, "FAILED") == 0) {
		// Message failed to send
		purple_debug_error("googlemessages", "Message %s failed to send\n", message_id);
		purple_notify_error(gma->pc, "Message Failed", "Failed to send message", 
			"Your message could not be delivered.", NULL);
	}
}

void
googlemessages_process_message_info(GoogleMessagesAccount *gma, const gchar *conversation_id, 
	const gchar *participant_id, const gchar *message_id, gint64 timestamp, JsonArray *message_info)
{
	guint len, i;
	const gchar *message_text = NULL;
	gboolean has_attachments = FALSE;
	
	if (!message_info) {
		return;
	}
	
	len = json_array_get_length(message_info);
	
	// Process each message info item
	for (i = 0; i < len; i++) {
		JsonObject *info = json_array_get_object_element(message_info, i);
		
		if (json_object_has_member(info, "text")) {
			message_text = json_object_get_string_member(info, "text");
		} else if (json_object_has_member(info, "attachment")) {
			has_attachments = TRUE;
			googlemessages_process_attachment(gma, conversation_id, participant_id, 
				json_object_get_object_member(info, "attachment"));
		} else if (json_object_has_member(info, "reaction")) {
			googlemessages_process_reaction(gma, conversation_id, participant_id,
				json_object_get_object_member(info, "reaction"));
		}
	}
	
	// Deliver text message if present
	if (message_text && *message_text) {
		// Skip our own messages
		if (g_hash_table_lookup(gma->sent_message_ids, message_id) != NULL) {
			purple_debug_info("googlemessages", "Skipping our own message %s\n", message_id);
			return;
		}
		
		purple_debug_info("googlemessages", "Delivering message: %s\n", message_text);
		purple_serv_got_im(gma->pc, participant_id, message_text, 
			PURPLE_MESSAGE_RECV, timestamp / 1000000);
	}
	
	// Handle messages with only attachments
	if (!message_text && has_attachments) {
		purple_serv_got_im(gma->pc, participant_id, "[Attachment]", 
			PURPLE_MESSAGE_RECV, timestamp / 1000000);
	}
}

void
googlemessages_process_attachment(GoogleMessagesAccount *gma, const gchar *conversation_id,
	const gchar *participant_id, JsonObject *attachment)
{
	const gchar *attachment_id;
	const gchar *mime_type;
	const gchar *name;
	
	attachment_id = json_object_has_member(attachment, "attachmentID") ?
		json_object_get_string_member(attachment, "attachmentID") : "unknown";
	mime_type = json_object_has_member(attachment, "mimeType") ?
		json_object_get_string_member(attachment, "mimeType") : "unknown";
	name = json_object_has_member(attachment, "name") ?
		json_object_get_string_member(attachment, "name") : "attachment";
	
	purple_debug_info("googlemessages", "Processing attachment %s (%s): %s\n",
		attachment_id, mime_type, name);
	
	// For now, just log the attachment - full implementation would download it
	purple_serv_got_im(gma->pc, participant_id, 
		g_strdup_printf("[Attachment: %s (%s)]", name, mime_type),
		PURPLE_MESSAGE_RECV | PURPLE_MESSAGE_SYSTEM, time(NULL));
}

void
googlemessages_process_reaction(GoogleMessagesAccount *gma, const gchar *conversation_id,
	const gchar *participant_id, JsonObject *reaction)
{
	const gchar *emoji;
	const gchar *target_message_id;
	
	emoji = json_object_has_member(reaction, "emoji") ?
		json_object_get_string_member(reaction, "emoji") : "👍";
	target_message_id = json_object_has_member(reaction, "targetMessageID") ?
		json_object_get_string_member(reaction, "targetMessageID") : "unknown";
	
	purple_debug_info("googlemessages", "Processing reaction %s on message %s from %s\n",
		emoji, target_message_id, participant_id);
	
	// Show reaction as a system message
	purple_serv_got_im(gma->pc, participant_id,
		g_strdup_printf("Reacted with %s", emoji),
		PURPLE_MESSAGE_RECV | PURPLE_MESSAGE_SYSTEM, time(NULL));
}

// Fallback function for original message processing
void
googlemessages_process_messages_from_longpoll(GoogleMessagesAccount *gma, JsonObject *obj)
{
	// Process new messages (original implementation)
	if (json_object_has_member(obj, "messages")) {
		JsonArray *messages = json_object_get_array_member(obj, "messages");
		guint len = json_array_get_length(messages);
		guint i;
		
		for (i = 0; i < len; i++) {
			JsonObject *message = json_array_get_object_element(messages, i);
			const gchar *participant_id = json_object_get_string_member(message, "participantID");
			const gchar *message_id = json_object_get_string_member(message, "messageID");
			gint64 timestamp = json_object_get_int_member(message, "timestamp");
			
			// Skip our own messages
			if (g_hash_table_lookup(gma->sent_message_ids, message_id) != NULL) {
				continue;
			}
			
			if (json_object_has_member(message, "messageInfo")) {
				JsonArray *message_info = json_object_get_array_member(message, "messageInfo");
				googlemessages_process_message_info(gma, NULL, participant_id, message_id,
					timestamp, message_info);
			}
		}
	}
}

static GList *
googlemessages_actions(
#if !PURPLE_VERSION_CHECK(3, 0, 0)
PurplePlugin *plugin, gpointer context
#else
PurpleConnection *pc
#endif
)
{
	GList *m = NULL;
	PurpleProtocolAction *act;

	// For now, we'll provide a basic action for testing QR login
	act = purple_protocol_action_new(_("Refresh QR Code"), NULL);
	m = g_list_append(m, act);

	return m;
}

void
googlemessages_login(PurpleAccount *account)
{
	PurpleConnection *pc;
	GoogleMessagesAccount *gma;
	const gchar *device_id;
	const gchar *session_id;
	const gchar *auth_token;
	PurpleConnectionFlags pc_flags;

	pc = purple_account_get_connection(account);
	
	pc_flags = purple_connection_get_flags(pc);
	pc_flags |= PURPLE_CONNECTION_FLAG_HTML;
	purple_connection_set_flags(pc, pc_flags);
	
	gma = g_new0(GoogleMessagesAccount, 1);
	gma->account = account;
	gma->pc = pc;
	gma->cookie_jar = purple_http_cookie_jar_new();
	gma->longpoll_buffer = g_byte_array_sized_new(GOOGLEMESSAGES_BUFFER_DEFAULT_SIZE);
	gma->longpoll_keepalive_pool = purple_http_keepalive_pool_new();
	gma->api_keepalive_pool = purple_http_keepalive_pool_new();
	gma->sent_message_ids = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	
	gma->conversations = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	gma->participants = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	
	device_id = purple_account_get_string(account, "device_id", NULL);
	session_id = purple_account_get_string(account, "session_id", NULL);
	auth_token = purple_account_get_string(account, "auth_token", NULL);
	
	if (device_id) {
		gma->device_id = g_strdup(device_id);
	} else {
		// Generate a random device ID
		gma->device_id = g_strdup_printf("purple_%ld_%d", time(NULL), g_random_int());
		purple_account_set_string(account, "device_id", gma->device_id);
	}
	
	if (session_id) {
		gma->session_id = g_strdup(session_id);
	}
	
	if (auth_token) {
		gma->auth_token = g_strdup(auth_token);
	}
	
	purple_connection_set_protocol_data(pc, gma);
		// Check if we should use QR code login
	gboolean use_qr_login = purple_account_get_bool(account, "use_qr_login", TRUE);
	
	// Check for Google cookies for cookie-based authentication
	const gchar *sid = purple_account_get_string(account, "cookie_sid", NULL);
	const gchar *hsid = purple_account_get_string(account, "cookie_hsid", NULL);
	const gchar *ssid = purple_account_get_string(account, "cookie_ssid", NULL);
	const gchar *osid = purple_account_get_string(account, "cookie_osid", NULL);
	const gchar *apisid = purple_account_get_string(account, "cookie_apisid", NULL);
	const gchar *sapisid = purple_account_get_string(account, "cookie_sapisid", NULL);
	
	gboolean has_required_cookies = (sid && *sid && hsid && *hsid && ssid && *ssid && 
	                                osid && *osid && apisid && *apisid && sapisid && *sapisid);
	
	if (!gma->auth_token && use_qr_login) {
		// Start QR code login process
		purple_connection_update_progress(pc, _("Starting QR Code Login"), 1, 3);
		googlemessages_login_with_qr(account);
		return;
	}
	
	if (!gma->auth_token && has_required_cookies && !use_qr_login) {
		// Start Google cookie-based authentication (Gaia pairing)
		purple_connection_update_progress(pc, _("Starting Google Authentication"), 1, 3);
		googlemessages_login_with_cookies(account);
		return;
	}
	
	if (!gma->auth_token) {
		purple_connection_error(gma->pc, PURPLE_CONNECTION_ERROR_AUTHENTICATION_IMPOSSIBLE,
			N_("Auth token is required. Please enable QR login or provide Google account cookies."));
		return;
	}
		purple_connection_update_progress(pc, _("Connecting"), 1, 3);
	
	// Get contacts/buddy list using protobuf
	googlemessages_get_contacts_pb(gma);
	
	// Get conversations using protobuf (initial sync with 50 conversations)
	googlemessages_get_conversations_pb(gma, 50);
	
	purple_connection_update_progress(pc, _("Connected"), 3, 3);
	purple_connection_set_state(pc, PURPLE_CONNECTION_CONNECTED);
	
	// Start long polling for new messages
	googlemessages_start_longpoll(gma);
	
	gma->active_client_timeout = g_timeout_add_seconds(GOOGLEMESSAGES_ACTIVE_CLIENT_TIMEOUT, 
		(GSourceFunc)googlemessages_start_longpoll, gma);
}


// QR Code Login Implementation
void
googlemessages_login_with_qr(PurpleAccount *account)
{
	PurpleConnection *pc = purple_account_get_connection(account);
	GoogleMessagesAccount *gma = purple_connection_get_protocol_data(pc);
	
	purple_debug_info("googlemessages", "Starting QR code login\n");
	
	// Start the QR login process
	googlemessages_qr_login_start(gma);
}

void
googlemessages_qr_login_start(GoogleMessagesAccount *gma)
{
	GoogleMessagesQRLogin *qr_login;
	
	qr_login = g_new0(GoogleMessagesQRLogin, 1);
	qr_login->gma = gma;
	qr_login->pc = gma->pc;
	qr_login->refresh_attempts = GOOGLEMESSAGES_QR_MAX_ATTEMPTS;
	qr_login->qr_start_time = time(NULL);
	qr_login->pairing_in_progress = FALSE;
	
	// Store the QR login context in the account
	purple_connection_set_protocol_data(gma->pc, qr_login);
	
	// Generate initial pairing key and QR code
	googlemessages_start_qr_pairing(gma);
}

void
googlemessages_start_qr_pairing(GoogleMessagesAccount *gma)
{
	GoogleMessagesQRLogin *qr_login = purple_connection_get_protocol_data(gma->pc);
	
	// Generate crypto keys for pairing (simplified version)
	gchar *aes_key = g_strdup("dummy_aes_key_32_bytes_long_here");
	gchar *hmac_key = g_strdup("dummy_hmac_key_32_bytes_here");
	qr_login->pairing_key = g_strdup_printf("pair_%ld_%d", time(NULL), g_random_int());
	
	// Generate QR code URL based on Google Messages format
	qr_login->qr_code_url = googlemessages_generate_qr_url(qr_login->pairing_key, aes_key, hmac_key);
	
	purple_debug_info("googlemessages", "Generated QR code URL: %s\n", qr_login->qr_code_url);
	
	// Display QR code to user
	googlemessages_qr_login_display(gma, qr_login);
	
	// Set up timeout for QR code expiry
	qr_login->timeout_handle = g_timeout_add_seconds(GOOGLEMESSAGES_QR_EXPIRY_TIME, 
		googlemessages_qr_login_timeout, qr_login);
	
	g_free(aes_key);
	g_free(hmac_key);
}

gchar*
googlemessages_generate_qr_url(const gchar *pairing_key, const gchar *aes_key, const gchar *hmac_key)
{
	// Create URL data similar to libgm implementation
	gchar *url_data = g_strdup_printf("{\"pairingKey\":\"%s\",\"aesKey\":\"%s\",\"hmacKey\":\"%s\"}", 
		pairing_key, aes_key, hmac_key);
	
	// Base64 encode the data
	gchar *encoded_data = g_base64_encode((const guchar*)url_data, strlen(url_data));
	
	// Construct the full QR URL
	gchar *qr_url = g_strdup_printf("https://support.google.com/messages/?p=web_computer#?c=%s", encoded_data);
	
	g_free(url_data);
	g_free(encoded_data);
	
	return qr_url;
}

static void
googlemessages_null_cb() {
}


#include <qrencode.h>

// From qrencode/qrenc.c
static gchar * 
qrcode_utf8_output(const QRcode *qrcode)
{
	GString *out = g_string_new(NULL);
	int x, y;
	int realwidth;
	const int margin = 1;
	const char *empty, *lowhalf, *uphalf, *full;

	empty = "\342\200\202";
	lowhalf = "\342\226\204";
	uphalf = "\342\226\200";
	full = "\342\226\210";

	realwidth = (qrcode->width + margin * 2);

	/* top margin */
	for (x = 0; x < realwidth; x++) {
		g_string_append(out, full);
	}
	g_string_append_c(out, '\n');

	/* data */
	for(y = 0; y < qrcode->width; y += 2) {
		unsigned char *row1, *row2;
		row1 = qrcode->data + y*qrcode->width;
		row2 = row1 + qrcode->width;

		for (x = 0; x < margin; x++) {
			g_string_append(out, full);
		}

		for (x = 0; x < qrcode->width; x++) {
			if(row1[x] & 1) {
				if(y < qrcode->width - 1 && row2[x] & 1) {
					g_string_append(out, empty);
				} else {
					g_string_append(out, lowhalf);
				}
			} else if(y < qrcode->width - 1 && row2[x] & 1) {
				g_string_append(out, uphalf);
			} else {
				g_string_append(out, full);
			}
		}

		for (x = 0; x < margin; x++) {
			g_string_append(out, full);
		}

		g_string_append_c(out, '\n');
	}

	/* bottom margin */
	for (x = 0; x < realwidth; x++) {
		g_string_append(out, full);
	}

	return g_string_free(out, FALSE);;
}

// Based on the PNG output of qrencode/qrenc
static void 
qrcode_tga_fillRow(unsigned char *row, int num, const unsigned char color[])
{
	int i;

	for(i = 0; i < num; i++) {
		memcpy(row, color, 4);
		row += 4;
	}
}

static guchar * 
qrcode_tga_output(const QRcode *qrcode, gsize *out_len)
{
	GString *out = g_string_new(NULL);
	unsigned char *row, *p;
	int x, y, xx, yy;
	int realwidth, rowlen;
	const int margin = 1;
	const int size = 3;
	static unsigned char fg_color[4] = {0, 0, 0, 255};
	static unsigned char bg_color[4] = {255, 255, 255, 255};

	realwidth = (qrcode->width + margin * 2) * size;
	
	// From the telegram-purple plugin, which borrowed from pidgin-opensteamworks plugin
	const unsigned char tga_header[] = {
		// No ID; no color map; uncompressed true color
		0, 0, 2,
		// No color map metadata
		0, 0, 0, 0, 0,
		// No offsets
		0, 0, 0, 0,
		// Dimensions
		realwidth & 0xFF, (realwidth/256) & 0xFF, realwidth & 0xFF, (realwidth/256) & 0xFF,
		// 32 bits per pixel
		32,
		// "Origin in upper left-hand corner"
		32
	};
	g_string_append_len(out, (const gchar *)tga_header, sizeof(tga_header));
	
	rowlen = realwidth * 4;
	row = g_new(unsigned char, rowlen);
	
	if(row == NULL) {
		g_string_free(out, TRUE);
		if (out_len != NULL) {
			*out_len = 0;
		}
		return NULL;
	}

	/* top margin */
	qrcode_tga_fillRow(row, realwidth, bg_color);
	for(y = 0; y < margin * size; y++) {
		g_string_append_len(out, (const gchar *)row, rowlen);
	}

	/* data */
	p = qrcode->data;
	for(y = 0; y < qrcode->width; y++) {
		qrcode_tga_fillRow(row, realwidth, bg_color);
		for(x = 0; x < qrcode->width; x++) {
			for(xx = 0; xx < size; xx++) {
				if(*p & 1) {
					memcpy(&row[((margin + x) * size + xx) * 4], fg_color, 4);
				}
			}
			p++;
		}
		for(yy = 0; yy < size; yy++) {
			g_string_append_len(out, (const gchar *)row, rowlen);
		}
	}
	/* bottom margin */
	qrcode_tga_fillRow(row, realwidth, bg_color);
	for(y = 0; y < margin * size; y++) {
		g_string_append_len(out, (const gchar *)row, rowlen);
	}

	if (out_len != NULL) {
		*out_len = out->len;
	}
	return (guchar *)g_string_free(out, FALSE);
}

void
googlemessages_qr_login_display(GoogleMessagesAccount *gma, GoogleMessagesQRLogin *qr_login)
{
	PurpleRequestUiOps *ui_ops = purple_request_get_ui_ops();
	gchar *message;
	gchar *instructions;

    guchar *qrcode_image = NULL;
    gsize qrcode_image_len = 0;
    gchar *qrcode_utf8 = NULL;

    QRcode *qrcode = QRcode_encodeString(qr_login->qr_code_url, 0, QR_ECLEVEL_L, QR_MODE_8, 1);
    qrcode_utf8 = qrcode_utf8_output(qrcode);
    qrcode_image = qrcode_tga_output(qrcode, &qrcode_image_len);
	
	instructions = g_strdup_printf(
		_("To connect to Google Messages:\n\n"
		"1. Open Google Messages on your Android phone\n"
		"2. Tap the three-dot menu and select 'Device pairing'\n"
		"3. Tap 'QR code scanner'\n\n"
		"This QR code will expire in %d seconds."),
		GOOGLEMESSAGES_QR_EXPIRY_TIME);
		
	message = g_strdup_printf(_("Google Messages QR Code Login"));
	
	if (!ui_ops->request_fields) {
		// The UI hasn't implemented the func we want, just output as a message instead
		
		gchar *msg_out;
		gpointer img_data = g_memdup2(qrcode_image, qrcode_image_len);
		int img_id = purple_imgstore_add_with_id(img_data, qrcode_image_len, NULL);

		if (img_id >= 0) {
			msg_out = g_strdup_printf("%s: <img id=\"%u\" src=\"purple-image:%u\" alt=\"%s\"/><br />%s", instructions, img_id, img_id, qr_login->qr_code_url, qrcode_utf8);
		} else {
			msg_out = g_strdup_printf("%s: %s<br />%s", instructions, qr_login->qr_code_url, qrcode_utf8);
		}
		
		purple_serv_got_im(gma->pc, _("Logon QR Code"), msg_out, PURPLE_MESSAGE_RECV | PURPLE_MESSAGE_IMAGES, time(NULL));
		
		g_free(msg_out);

	} else {
        // Use request fields to display the QR code
        PurpleRequestFields *fields = purple_request_fields_new();
        PurpleRequestFieldGroup *group = purple_request_field_group_new(NULL);
        purple_request_fields_add_group(fields, group);

        PurpleRequestField *field;
        field = purple_request_field_string_new("qr_string", _("QR Code Data"), qr_login->qr_code_url, FALSE);
        purple_request_field_string_set_editable(field, FALSE);
        purple_request_field_group_add_field(group, field);

        field = purple_request_field_image_new("qr_image", _("QR Code Image"), (const gchar *)qrcode_image, qrcode_image_len);
        purple_request_field_image_set_scale(field, 2, 2);
        purple_request_field_group_add_field(group, field);

        field = purple_request_field_string_new("qr_code", _("QR Code Data"), qrcode_utf8, TRUE);
        purple_request_field_string_set_editable(field, FALSE);
        purple_request_field_group_add_field(group, field);

        const gchar *username = purple_account_get_username(gma->account);

        purple_request_fields(
            gma->pc, /*handle*/
            _("Logon QR Code"), /*title*/
            message, /*primary*/
            instructions, /*secondary*/
            fields, /*fields*/
            _("OK"), G_CALLBACK(googlemessages_null_cb), /*OK*/
            _("Dismiss"), G_CALLBACK(googlemessages_null_cb), /*Cancel*/
            NULL, /*account*/
            username, /*username*/
            NULL, /*conversation*/
            NULL /*data*/
        );
        
    }

    g_free(qrcode_image);
    g_free(qrcode_utf8);
	
	purple_debug_info("googlemessages", "QR code displayed to user\n");
	
	g_free(message);
	g_free(instructions);
}

gboolean
googlemessages_qr_login_timeout(gpointer data)
{
	GoogleMessagesQRLogin *qr_login = (GoogleMessagesQRLogin*)data;
	
	qr_login->timeout_handle = 0;
	qr_login->refresh_attempts--;
	
	if (qr_login->refresh_attempts <= 0) {
		googlemessages_qr_login_failed(qr_login, _("QR code login timed out. Please try again."));
		return FALSE;
	}
	
	purple_debug_info("googlemessages", "QR code expired, refreshing... (%d attempts left)\n", 
		qr_login->refresh_attempts);
	
	// Refresh the QR code
	googlemessages_refresh_qr_code(qr_login);
	
	return FALSE; // Don't repeat this timeout
}

void
googlemessages_refresh_qr_code(GoogleMessagesQRLogin *qr_login)
{
	// Clean up old QR code
	g_free(qr_login->qr_code_url);
	g_free(qr_login->pairing_key);
	
	// Update start time
	qr_login->qr_start_time = time(NULL);
	
	// Generate new QR code
	googlemessages_start_qr_pairing(qr_login->gma);
}

void
googlemessages_qr_login_success(GoogleMessagesQRLogin *qr_login, const gchar *auth_data)
{
	GoogleMessagesAccount *gma = qr_login->gma;
	PurpleAccount *account = purple_connection_get_account(qr_login->pc);
	
	purple_debug_info("googlemessages", "QR code login successful!\n");
	
	// Parse and store the authentication data
	// In a real implementation, this would parse the actual auth response
	gma->auth_token = g_strdup(auth_data);
	purple_account_set_string(account, "auth_token", gma->auth_token);
	
	// Clean up QR login
	googlemessages_qr_login_cleanup(qr_login);
		// Continue with normal login process
	purple_connection_update_progress(qr_login->pc, _("QR Login Successful"), 2, 3);
	
	// Get contacts/buddy list using protobuf
	googlemessages_get_contacts_pb(gma);
	
	// Get conversations using protobuf (initial sync with 50 conversations)
	googlemessages_get_conversations_pb(gma, 50);
	
	purple_connection_update_progress(qr_login->pc, _("Connected"), 3, 3);
	purple_connection_set_state(qr_login->pc, PURPLE_CONNECTION_CONNECTED);
	
	// Start long polling for new messages
	googlemessages_start_longpoll(gma);
	
	gma->active_client_timeout = g_timeout_add_seconds(GOOGLEMESSAGES_ACTIVE_CLIENT_TIMEOUT, 
		(GSourceFunc)googlemessages_start_longpoll, gma);
}

void
googlemessages_qr_login_failed(GoogleMessagesQRLogin *qr_login, const gchar *error_message)
{
	purple_debug_error("googlemessages", "QR code login failed: %s\n", error_message);
	
	purple_connection_error(qr_login->pc, PURPLE_CONNECTION_ERROR_AUTHENTICATION_FAILED, error_message);
	
	googlemessages_qr_login_cleanup(qr_login);
}

void
googlemessages_qr_login_cleanup(GoogleMessagesQRLogin *qr_login)
{
	if (qr_login->timeout_handle) {
		g_source_remove(qr_login->timeout_handle);
		qr_login->timeout_handle = 0;
	}
	
	g_free(qr_login->qr_code_url);
	g_free(qr_login->pairing_key);
	g_free(qr_login);
}

// Cookie-based authentication implementation (Google Gaia pairing)
void
googlemessages_login_with_cookies(PurpleAccount *account)
{
	PurpleConnection *pc = purple_account_get_connection(account);
	GoogleMessagesAccount *gma = purple_connection_get_protocol_data(pc);
	
	purple_debug_info("googlemessages", "Starting Google cookie-based authentication\n");
	
	// Start the Gaia pairing process
	googlemessages_gaia_pairing_start(gma);
}

static void
googlemessages_gaia_signin_cb(PurpleHttpConnection *http_conn, PurpleHttpResponse *response, gpointer user_data)
{
	GoogleMessagesAccount *gma = user_data;
	JsonParser *parser;
	JsonNode *root;
	JsonObject *obj;
	GError *error = NULL;
	const gchar *data;
	gsize len;
	
	if (!purple_http_response_is_successful(response)) {
		purple_debug_error("googlemessages", "Failed to sign in with Google: %s\n", 
			purple_http_response_get_error(response));
		googlemessages_gaia_pairing_failed(gma, _("Failed to authenticate with Google. Please check your cookies."));
		return;
	}
		data = purple_http_response_get_data(response, &len);
	purple_debug_info("googlemessages", "Gaia signin response: %.*s\n", (int)len, data);
	
	parser = json_parser_new();
	if (!json_parser_load_from_data(parser, data, len, &error)) {
		purple_debug_error("googlemessages", "Failed to parse Google sign-in response: %s\n", error->message);
		g_error_free(error);
		g_object_unref(parser);
		googlemessages_gaia_pairing_failed(gma, _("Failed to parse authentication response."));
		return;
	}
	
	root = json_parser_get_root(parser);
	if (!JSON_NODE_HOLDS_OBJECT(root)) {
		g_object_unref(parser);
		googlemessages_gaia_pairing_failed(gma, _("Invalid authentication response format."));
		return;
	}
	
	obj = json_node_get_object(root);
	
	// Use enhanced pairing session setup
	googlemessages_gaia_setup_pairing_session(gma, obj);
	
	g_object_unref(parser);
}

void
googlemessages_gaia_pairing_start(GoogleMessagesAccount *gma)
{
	purple_debug_info("googlemessages", "Starting Google Gaia pairing (enhanced)\n");
		// Step 1: Sign in to Gaia and get token (using protobuf like golang gmessages)
	googlemessages_gaia_signin_get_token_pb(gma);
}

void
googlemessages_gaia_pairing_success(GoogleMessagesAccount *gma, const gchar *phone_id, const gchar *auth_data)
{
	purple_debug_info("googlemessages", "Google Gaia pairing successful for device: %s\n", phone_id);
		// Continue with normal login process
	purple_connection_update_progress(gma->pc, _("Google Authentication Successful"), 2, 3);
	
	// Get contacts/buddy list using protobuf
	googlemessages_get_contacts_pb(gma);
	
	// Get conversations using protobuf (initial sync with 50 conversations)
	googlemessages_get_conversations_pb(gma, 50);
	
	purple_connection_update_progress(gma->pc, _("Connected"), 3, 3);
	purple_connection_set_state(gma->pc, PURPLE_CONNECTION_CONNECTED);
	
	// Start long polling for new messages
	googlemessages_start_longpoll(gma);
	
	gma->active_client_timeout = g_timeout_add_seconds(GOOGLEMESSAGES_ACTIVE_CLIENT_TIMEOUT, 
		(GSourceFunc)googlemessages_start_longpoll, gma);
}

void
googlemessages_gaia_pairing_failed(GoogleMessagesAccount *gma, const gchar *error_message)
{
	purple_debug_error("googlemessages", "Google Gaia pairing failed: %s\n", error_message);
	
	purple_connection_error(gma->pc, PURPLE_CONNECTION_ERROR_AUTHENTICATION_FAILED, error_message);
}

static gboolean
plugin_load(PurplePlugin *plugin, GError **error)
{
	return TRUE;
}

static gboolean
plugin_unload(PurplePlugin *plugin, GError **error)
{
	purple_signals_disconnect_by_handle(plugin);
	return TRUE;
}

#if PURPLE_VERSION_CHECK(3, 0, 0)

G_MODULE_EXPORT GType googlemessages_protocol_get_type(void);
#define GOOGLEMESSAGES_TYPE_PROTOCOL			(googlemessages_protocol_get_type())
#define GOOGLEMESSAGES_PROTOCOL(obj)			(G_TYPE_CHECK_INSTANCE_CAST((obj), GOOGLEMESSAGES_TYPE_PROTOCOL, GoogleMessagesProtocol))
#define GOOGLEMESSAGES_PROTOCOL_CLASS(klass)		(G_TYPE_CHECK_CLASS_CAST((klass), GOOGLEMESSAGES_TYPE_PROTOCOL, GoogleMessagesProtocolClass))
#define GOOGLEMESSAGES_IS_PROTOCOL(obj)		(G_TYPE_CHECK_INSTANCE_TYPE((obj), GOOGLEMESSAGES_TYPE_PROTOCOL))
#define GOOGLEMESSAGES_IS_PROTOCOL_CLASS(klass)	(G_TYPE_CHECK_CLASS_TYPE((klass), GOOGLEMESSAGES_TYPE_PROTOCOL))
#define GOOGLEMESSAGES_PROTOCOL_GET_CLASS(obj)	(G_TYPE_INSTANCE_GET_CLASS((obj), GOOGLEMESSAGES_TYPE_PROTOCOL, GoogleMessagesProtocolClass))

typedef struct _GoogleMessagesProtocol
{
	PurpleProtocol parent;
} GoogleMessagesProtocol;

typedef struct _GoogleMessagesProtocolClass
{
	PurpleProtocolClass parent_class;
} GoogleMessagesProtocolClass;

static void
googlemessages_protocol_init(PurpleProtocol *prpl_info)
{
	PurpleProtocol *plugin = prpl_info, *info = prpl_info;

	info->id = GOOGLEMESSAGES_PLUGIN_ID;
	info->name = "Google Messages";

	prpl_info->options = OPT_PROTO_NO_PASSWORD;
	prpl_info->account_options = googlemessages_add_account_options(prpl_info->account_options);
}

static void
googlemessages_protocol_class_init(PurpleProtocolClass *prpl_info)
{
	prpl_info->login = googlemessages_login;
	prpl_info->close = googlemessages_close;
	prpl_info->status_types = googlemessages_status_types;
	prpl_info->list_icon = googlemessages_list_icon;
}

static void
googlemessages_protocol_client_iface_init(PurpleProtocolClientIface *prpl_info)
{
	prpl_info->get_actions = googlemessages_actions;
	prpl_info->status_text = googlemessages_status_text;
	prpl_info->tooltip_text = googlemessages_tooltip_text;
	prpl_info->buddy_free = googlemessages_buddy_free;
 	prpl_info->offline_message = googlemessages_offline_message;
}

static void
googlemessages_protocol_server_iface_init(PurpleProtocolServerIface *prpl_info)
{
	prpl_info->set_idle = googlemessages_set_idle;
}

static void 
googlemessages_protocol_im_iface_init(PurpleProtocolIMIface *prpl_info)
{
	prpl_info->send = googlemessages_send_im_pb;
	prpl_info->send_typing = googlemessages_send_typing;
}

static PurpleProtocol *googlemessages_protocol;

PURPLE_DEFINE_TYPE_EXTENDED(
	GoogleMessagesProtocol, googlemessages_protocol, PURPLE_TYPE_PROTOCOL, 0,

	PURPLE_IMPLEMENT_INTERFACE_STATIC(PURPLE_TYPE_PROTOCOL_IM_IFACE,
	                                  googlemessages_protocol_im_iface_init)

	PURPLE_IMPLEMENT_INTERFACE_STATIC(PURPLE_TYPE_PROTOCOL_CLIENT_IFACE,
	                                  googlemessages_protocol_client_iface_init)

	PURPLE_IMPLEMENT_INTERFACE_STATIC(PURPLE_TYPE_PROTOCOL_SERVER_IFACE,
	                                  googlemessages_protocol_server_iface_init)
);

static gboolean
libpurple3_plugin_load(PurplePlugin *plugin, GError **error)
{
	googlemessages_protocol_register_type(plugin);
	googlemessages_protocol = purple_protocols_add(GOOGLEMESSAGES_TYPE_PROTOCOL, error);
	if (!googlemessages_protocol)
		return FALSE;

	return plugin_load(plugin, error);
}

static gboolean
libpurple3_plugin_unload(PurplePlugin *plugin, GError **error)
{
	if (!plugin_unload(plugin, error))
		return FALSE;

	if (!purple_protocols_remove(googlemessages_protocol, error))
		return FALSE;

	return TRUE;
}

static PurplePluginInfo *
plugin_query(GError **error)
{
#ifdef ENABLE_NLS
	bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
	bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
#endif

	return purple_plugin_info_new(
		"id",          GOOGLEMESSAGES_PLUGIN_ID,
		"name",        "Google Messages",
		"version",     GOOGLEMESSAGES_PLUGIN_VERSION,
		"category",    N_("Protocol"),
		"summary",     N_("Google Messages Protocol Plugin."),
		"description", N_("Adds Google Messages support to libpurple."),
		"website",     "https://github.com/EionRobb/purple-google-messages/",
		"abi-version", PURPLE_ABI_VERSION,
		"flags",       PURPLE_PLUGIN_INFO_FLAGS_INTERNAL |
		               PURPLE_PLUGIN_INFO_FLAGS_AUTO_LOAD,
		NULL
	);
}

PURPLE_PLUGIN_INIT(googlemessages, plugin_query,
		libpurple3_plugin_load, libpurple3_plugin_unload);

#else
	
// Normally set in core.c in purple3
void _purple_socket_init(void);
void _purple_socket_uninit(void);

static gboolean
libpurple2_plugin_load(PurplePlugin *plugin)
{
	_purple_socket_init();
	purple_http_init();
	
	return plugin_load(plugin, NULL);
}

static gboolean
libpurple2_plugin_unload(PurplePlugin *plugin)
{
	_purple_socket_uninit();
	purple_http_uninit();
	
	return plugin_unload(plugin, NULL);
}

static PurplePluginInfo info =
{
	PURPLE_PLUGIN_MAGIC,
	PURPLE_MAJOR_VERSION,
	PURPLE_MINOR_VERSION,
	PURPLE_PLUGIN_PROTOCOL,                             /**< type           */
	NULL,                                               /**< ui_requirement */
	0,                                                  /**< flags          */
	NULL,                                               /**< dependencies   */
	PURPLE_PRIORITY_DEFAULT,                            /**< priority       */

	GOOGLEMESSAGES_PLUGIN_ID,                          /**< id             */
	N_("Google Messages"),                             /**< name           */
	GOOGLEMESSAGES_PLUGIN_VERSION,                     /**< version        */
	                                 
	N_("Google Messages Protocol Plugin."),            /**< summary        */
	                                                  
	N_("Adds Google Messages support to libpurple."), /**< description    */
	"Eion Robb <eionrobb+googlemessages@gmail.com>",  /**< author         */
	"https://github.com/EionRobb/purple-google-messages/", /**< homepage   */

	libpurple2_plugin_load,                            /**< load           */
	libpurple2_plugin_unload,                          /**< unload         */
	NULL,                                              /**< destroy        */

	NULL,                                              /**< ui_info        */
	NULL,                                              /**< extra_info     */
	NULL,                                              /**< prefs_info     */
	NULL,                                              /**< actions        */

	/* padding */
	NULL,
	NULL,
	NULL,
	NULL
};

void 
googlemessages_close(PurpleConnection *pc)
{
    GoogleMessagesAccount *gma = purple_connection_get_protocol_data(pc);
    
    purple_debug_info("googlemessages", "Closing connection\n");
    
    if (gma) {
        // Cancel QR login if active
        if (gma->qr_login_active && gma->qr_pairing_key) {
            // QR login cleanup - just reset QR state
        }
        
        // Stop any timers
        if (gma->poll_timeout) {
            purple_timeout_remove(gma->poll_timeout);
            gma->poll_timeout = 0;
        }
        
        // Free account data
        g_free(gma->device_id);
        g_free(gma->auth_token);
        g_free(gma->qr_pairing_key);
        g_free(gma->qr_aes_key);
        g_free(gma->qr_hmac_key);
        g_free(gma);
        pc->proto_data = NULL;
    }
    
    purple_connection_set_state(pc, PURPLE_DISCONNECTED);
}


GList *
googlemessages_status_types(PurpleAccount *account)
{
    GList *types = NULL;
    PurpleStatusType *status;
    
    status = purple_status_type_new_full(PURPLE_STATUS_AVAILABLE, NULL, NULL, TRUE, TRUE, FALSE);
    types = g_list_append(types, status);
    
    status = purple_status_type_new_full(PURPLE_STATUS_AWAY, NULL, NULL, TRUE, TRUE, FALSE);
    types = g_list_append(types, status);
    
    status = purple_status_type_new_full(PURPLE_STATUS_OFFLINE, NULL, NULL, TRUE, TRUE, FALSE);
    types = g_list_append(types, status);
    
    return types;
}

const char *
googlemessages_list_icon(PurpleAccount *account, PurpleBuddy *buddy)
{
    return "googlemessages";
}

gchar *
googlemessages_status_text(PurpleBuddy *buddy)
{
    PurplePresence *presence = purple_buddy_get_presence(buddy);
    PurpleStatus *status = purple_presence_get_active_status(presence);
    const char *status_id = purple_status_get_id(status);
    
    if (purple_strequal(status_id, "away")) {
        return g_strdup("Away");
    } else if (purple_strequal(status_id, "offline")) {
        return g_strdup("Offline");
    }
    
    return NULL;
}

void
googlemessages_tooltip_text(PurpleBuddy *buddy, PurpleNotifyUserInfo *user_info, gboolean full)
{
    PurplePresence *presence = purple_buddy_get_presence(buddy);
    PurpleStatus *status = purple_presence_get_active_status(presence);
    const char *status_name = purple_status_get_name(status);
    
    purple_notify_user_info_add_pair(user_info, "Status", status_name);
    
    if (full) {
        const char *phone = purple_blist_node_get_string(&buddy->node, "phone");
        if (phone) {
            purple_notify_user_info_add_pair(user_info, "Phone", phone);
        }
    }
}

gboolean
googlemessages_offline_message(const PurpleBuddy *buddy)
{
    return TRUE;
}
static void
init_plugin(PurplePlugin *plugin)
{
	PurplePluginInfo *info;
	PurplePluginProtocolInfo *prpl_info = g_new0(PurplePluginProtocolInfo, 1);
	
#ifdef ENABLE_NLS
	bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
	bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
#endif
	
	info = plugin->info;
	if (info == NULL) {
		plugin->info = info = g_new0(PurplePluginInfo, 1);
	}
	
	prpl_info->options = OPT_PROTO_NO_PASSWORD;
	prpl_info->protocol_options = googlemessages_add_account_options(prpl_info->protocol_options);

	prpl_info->login = googlemessages_login;
	prpl_info->close = googlemessages_close;
	prpl_info->status_types = googlemessages_status_types;
	prpl_info->list_icon = googlemessages_list_icon;
	prpl_info->status_text = googlemessages_status_text;
	prpl_info->tooltip_text = googlemessages_tooltip_text;
	prpl_info->buddy_free = googlemessages_buddy_free;
	prpl_info->offline_message = googlemessages_offline_message;
	
	prpl_info->set_idle = googlemessages_set_idle;
	
	prpl_info->send_im = googlemessages_send_im_pb;
	prpl_info->send_typing = googlemessages_send_typing;
	
	info->extra_info = prpl_info;
	#if PURPLE_MINOR_VERSION >= 5
		prpl_info->struct_size = sizeof(PurplePluginProtocolInfo);
	#endif
	
	info->actions = googlemessages_actions;
}
	
PURPLE_INIT_PLUGIN(googlemessages, init_plugin, info);

#endif

// Enhanced Gaia signin implementation (based on libgm's signInGaiaGetToken)
void
googlemessages_gaia_signin_get_token(GoogleMessagesAccount *gma)
{
	PurpleHttpRequest *request;
	JsonObject *request_obj;
	JsonObject *auth_message;
	JsonObject *inner;
	JsonObject *device_id_obj;
	JsonObject *some_data;
	gchar *request_id;
	gchar *device_id_str;
	gchar *postdata;
	
	purple_debug_info("googlemessages", "Getting Gaia signin token\n");
	
	// Generate UUID-style request ID and device ID (like libgm)
	request_id = g_strdup_printf("%08x-%04x-%04x-%04x-%012x", 
		g_random_int(), g_random_int() & 0xFFFF, 
		(g_random_int() & 0x0FFF) | 0x4000,  // Version 4 UUID
		(g_random_int() & 0x3FFF) | 0x8000,  // Variant bits
		g_random_int());
	
	device_id_str = g_strdup_printf("messages-web-%s", gma->device_id);
	
	// Build SignInGaiaRequest with someData field (like libgm)
	request_obj = json_object_new();
	
	// Auth message with proper config version
	auth_message = json_object_new();
	json_object_set_string_member(auth_message, "requestID", request_id);
	json_object_set_string_member(auth_message, "network", "https://instantmessaging-pa.googleapis.com");
	json_object_set_string_member(auth_message, "configVersion", "CONFIG_MESSAGE_UNKNOWN");
	json_object_set_object_member(request_obj, "authMessage", auth_message);
	
	// Inner object with device ID and someData
	inner = json_object_new();
	device_id_obj = json_object_new();
	json_object_set_int_member(device_id_obj, "unknownInt1", 3);
	json_object_set_string_member(device_id_obj, "deviceID", device_id_str);
	json_object_set_object_member(inner, "deviceID", device_id_obj);
	
	// Add someData field (this would contain the public key in libgm)
	some_data = json_object_new();
	json_object_set_string_member(some_data, "someData", "dummy_key_data");  // Placeholder
	json_object_set_object_member(inner, "someData", some_data);
	
	json_object_set_object_member(request_obj, "inner", inner);
	json_object_set_string_member(request_obj, "network", "https://instantmessaging-pa.googleapis.com");
	
	// Convert to JSON string
	JsonGenerator *generator = json_generator_new();
	JsonNode *root = json_node_new(JSON_NODE_OBJECT);
	json_node_set_object(root, request_obj);
	json_generator_set_root(generator, root);
	postdata = json_generator_to_data(generator, NULL);
	
	purple_debug_info("googlemessages", "Gaia signin request: %s\n", postdata);
		// Create HTTP request to Google's SignInGaia endpoint
	request = purple_http_request_new("https://instantmessaging-pa.clients6.google.com/$rpc/google.internal.communications.instantmessaging.v1.Registration/SignInGaia");
	purple_http_request_set_keepalive_pool(request, gma->api_keepalive_pool);
	purple_http_request_set_method(request, "POST");
	purple_http_request_set_contents(request, postdata, -1);
	
	// Set authentication headers with cookies
	googlemessages_set_auth_headers(gma, request);
	purple_http_request_header_set(request, "Content-Type", "application/json");
	// Send the request
	purple_http_request(gma->pc, request, googlemessages_gaia_signin_cb, gma);
	
	// Cleanup
	purple_http_request_unref(request);
	g_free(request_id);
	g_free(device_id_str);
	g_free(postdata);
	json_node_free(root);
	g_object_unref(generator);
	json_object_unref(request_obj);
}

void
googlemessages_gaia_setup_pairing_session(GoogleMessagesAccount *gma, JsonObject *signin_response)
{
	purple_debug_info("googlemessages", "Setting up Gaia pairing session\n");
	
	// Extract tachyon auth token if present
	if (json_object_has_member(signin_response, "tokenData")) {
		JsonObject *token_data = json_object_get_object_member(signin_response, "tokenData");
		if (json_object_has_member(token_data, "tachyonAuthToken")) {
			const gchar *auth_token = json_object_get_string_member(token_data, "tachyonAuthToken");
			if (auth_token && *auth_token) {
				// Update our auth token
				g_free(gma->auth_token);
				gma->auth_token = g_strdup(auth_token);
				purple_account_set_string(gma->account, "auth_token", gma->auth_token);
				purple_debug_info("googlemessages", "Updated tachyon auth token\n");
			}
		}
	}
	
	// Extract device data and find primary devices
	if (json_object_has_member(signin_response, "deviceData")) {
		JsonObject *device_data = json_object_get_object_member(signin_response, "deviceData");
		
		// Update browser and mobile device info
		if (json_object_has_member(device_data, "deviceWrapper")) {
			JsonObject *device_wrapper = json_object_get_object_member(device_data, "deviceWrapper");
			if (json_object_has_member(device_wrapper, "device")) {
				JsonObject *device = json_object_get_object_member(device_wrapper, "device");
				if (json_object_has_member(device, "sourceID")) {
					const gchar *source_id = json_object_get_string_member(device, "sourceID");
					purple_debug_info("googlemessages", "Device source ID: %s\n", source_id);
				}
			}
		}
		
		// Look for primary devices in unknownItems2 (like libgm does)
		gboolean found_primary_device = FALSE;
		gchar *dest_reg_id = NULL;
				if (json_object_has_member(device_data, "unknownItems2")) {
			JsonArray *unknown_items2 = json_object_get_array_member(device_data, "unknownItems2");
			guint len = json_array_get_length(unknown_items2);
			guint i;
			
			for (i = 0; i < len; i++) {
				JsonObject *item = json_array_get_object_element(unknown_items2, i);
				if (json_object_has_member(item, "unknownInt4")) {
					gint64 unknown_int4 = json_object_get_int_member(item, "unknownInt4");
					if (unknown_int4 == 1) {  // Primary device indicator
						if (json_object_has_member(item, "destOrSourceUUID")) {
							dest_reg_id = g_strdup(json_object_get_string_member(item, "destOrSourceUUID"));
							found_primary_device = TRUE;
							purple_debug_info("googlemessages", "Found primary device: %s\n", dest_reg_id);
							break;
						}
					}
				}
			}
		}
		
		if (!found_primary_device) {
			purple_debug_error("googlemessages", "No primary devices found for pairing\n");
			googlemessages_gaia_pairing_failed(gma, _("No devices found. Make sure you've enabled account pairing in the Google Messages app on your phone."));
			g_free(dest_reg_id);
			return;
		}
		
		// For now, complete the authentication with the token we got
		// In a full implementation, this is where we'd start the emoji pairing process
		purple_debug_info("googlemessages", "Google Gaia setup complete, proceeding with simplified auth\n");
		
		const gchar *phone_id = dest_reg_id ? dest_reg_id : "unknown";
		googlemessages_gaia_pairing_success(gma, phone_id, gma->auth_token);
		
		g_free(dest_reg_id);
		return;
	}
		// If we got here, we have a token but no device data - proceed anyway
	if (gma->auth_token) {
		purple_debug_info("googlemessages", "Got auth token but no device data, proceeding\n");
		googlemessages_gaia_pairing_success(gma, "unknown", gma->auth_token);
	} else {
		googlemessages_gaia_pairing_failed(gma, _("No authentication token received from Google."));
	}
}

// Simplified conversation sync (stub implementation)
void
googlemessages_sync_conversations(GoogleMessagesAccount *gma, gboolean minimal_sync)
{
	purple_debug_info("googlemessages", "Conversation sync not yet implemented (minimal: %s)\n", 
		minimal_sync ? "true" : "false");
	// TODO: Implement full conversation sync
}

void
googlemessages_process_conversation(GoogleMessagesAccount *gma, JsonObject *conv, const gchar *source)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Conversation processing not yet implemented\n");
}

void
googlemessages_process_participant(GoogleMessagesAccount *gma, JsonObject *participant, const gchar *conv_id)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Participant processing not yet implemented\n");
}

void
googlemessages_handle_incoming_message(GoogleMessagesAccount *gma, JsonObject *message_data)
{
	// Stub implementation - use existing message handling for now
	purple_debug_info("googlemessages", "Enhanced message handling not yet implemented\n");
}

void
googlemessages_handle_special_message(GoogleMessagesAccount *gma, JsonObject *message_data)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Special message handling not yet implemented\n");
}

void
googlemessages_request_conversation_messages(GoogleMessagesAccount *gma, const gchar *conv_id, const gchar *message_id, gint count)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Conversation message request not yet implemented\n");
}

void
googlemessages_handle_message_reactions(GoogleMessagesAccount *gma, JsonObject *message_data)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Message reactions not yet implemented\n");
}

void
googlemessages_handle_message_attachments(GoogleMessagesAccount *gma, JsonObject *message_data)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Message attachments not yet implemented\n");
}

void
googlemessages_handle_message_status(GoogleMessagesAccount *gma, JsonObject *message_data)
{
	// Stub implementation
	purple_debug_info("googlemessages", "Message status not yet implemented\n");
}
