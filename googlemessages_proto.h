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

#ifndef _GOOGLEMESSAGES_PROTO_H_
#define _GOOGLEMESSAGES_PROTO_H_

#include <purple.h>
#include <json-glib/json-glib.h>
#include <protobuf-c/protobuf-c.h>
#include "purplecompat.h"
#include "http.h"
#include "googlemessages.pb-c.h"
#include "googlechat_pblite.h"

// Google Messages Account structure
typedef struct {
	PurpleAccount *account;
	PurpleConnection *pc;
	
	PurpleHttpCookieJar *cookie_jar;
	gchar *auth_token;
	gchar *session_id;
	gchar *device_id;
	gchar *self_participant_id;
	
	gint64 last_message_timestamp;
	PurpleConversation *last_conversation_focused;
	guint poll_timeout;
	gint server_time_offset;
	
	GByteArray *longpoll_buffer;
	guint longpoll_watchdog;
	PurpleHttpConnection *longpoll_connection;
	PurpleHttpKeepalivePool *longpoll_keepalive_pool;
	PurpleHttpKeepalivePool *api_keepalive_pool;
	gint idle_time;
	gint active_client_timeout;
	gint last_data_received;
	
	GHashTable *conversations;        // conversation_id -> conversation_data
	GHashTable *participants;        // participant_id -> participant_data  
	GHashTable *sent_message_ids;    // message_id -> timestamp
	
	guint refresh_token_timeout;
	
	// QR login related fields
	gboolean qr_login_active;
	gchar *qr_pairing_key;
	gchar *qr_aes_key;
	gchar *qr_hmac_key;
} GoogleMessagesAccount;

// Protocol constants based on mautrix-gmessages analysis
// Note: Base URLs are now defined in libgooglemessages.h with proper RPC endpoints
#define GOOGLEMESSAGES_UPLOAD_URL "https://instantmessaging-upload-pa.googleapis.com"
#define GOOGLEMESSAGES_USER_AGENT "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"

// Action types from the Google Messages protocol
typedef enum _GoogleMessagesActionType {
    GM_ACTION_LIST_CONVERSATIONS = 1,
    GM_ACTION_LIST_CONTACTS = 2,
    GM_ACTION_SEND_MESSAGE = 3,
    GM_ACTION_GET_CONVERSATION = 4,
    GM_ACTION_LIST_MESSAGES = 5,
    GM_ACTION_RECEIVE_MESSAGES = 6,
    GM_ACTION_SEND_REACTION = 7,
    GM_ACTION_MESSAGE_READ = 8,
    GM_ACTION_TYPING_UPDATE = 9
} GoogleMessagesActionType;

// Message types
typedef enum {
    GM_MSG_TYPE_UNKNOWN = 0,
    GM_MSG_TYPE_SMS = 1,
    GM_MSG_TYPE_MMS = 2,
    GM_MSG_TYPE_RCS = 3
} GoogleMessagesMessageType;

// Message status
typedef enum {
    GM_STATUS_UNKNOWN = 0,
    GM_STATUS_OUTGOING_COMPLETE = 1,
    GM_STATUS_OUTGOING_DELIVERED = 2,
    GM_STATUS_OUTGOING_DISPLAYED = 3,
    GM_STATUS_INCOMING = 4
} GoogleMessagesMessageStatus;

// Protocol structures based on protobuf definitions

typedef struct _GoogleMessagesContact {
    gchar *participant_id;
    gchar *name;
    gchar *phone_number;
    gchar *formatted_number;
    gchar *avatar_hex_color;
    gchar *contact_id;
    gboolean unknown_bool;
} GoogleMessagesContact;

typedef struct _GoogleMessagesMessage {
    gchar *message_id;
    GoogleMessagesMessageType msg_type;
    GoogleMessagesMessageStatus status;
    gint64 timestamp;
    gchar *conversation_id;
    gchar *participant_id;
    gchar *content;
    gchar *tmp_id;
    gchar *subject;
    gint64 type;
} GoogleMessagesMessage;

typedef struct _GoogleMessagesConversation {
    gchar *conversation_id;
    gchar *name;
    GPtrArray *participants; // Array of participant IDs
    gint64 last_message_timestamp;
    gboolean is_group_conversation;
} GoogleMessagesConversation;

typedef struct {
    gchar *request_id;
    gchar *tachyon_auth_token;
} GoogleMessagesAuthMessage;

// Protocol functions - protobuf based
Googlemessages__SendMessageRequest *googlemessages_create_send_message_request_pb(const gchar *conversation_id, const gchar *content, const gchar *tmp_id);
Googlemessages__ListContactsRequest *googlemessages_create_list_contacts_request_pb(void);
Googlemessages__ListConversationsRequest *googlemessages_create_list_conversations_request_pb(gint64 count);

// Response parsing functions - protobuf based
GoogleMessagesContact *googlemessages_parse_contact_pb(Googlemessages__Contact *contact_pb);
GoogleMessagesMessage *googlemessages_parse_message_pb(Googlemessages__Message *message_pb);
GoogleMessagesConversation *googlemessages_parse_conversation_pb(Googlemessages__Conversation *conv_pb);

// Processing functions for protobuf-parsed data
void googlemessages_process_conversation_pb(GoogleMessagesAccount *gma, GoogleMessagesConversation *conversation);

// Protobuf memory management
void googlemessages_free_send_message_request_pb(Googlemessages__SendMessageRequest *request);
void googlemessages_free_list_contacts_request_pb(Googlemessages__ListContactsRequest *request);
void googlemessages_free_list_conversations_request_pb(Googlemessages__ListConversationsRequest *request);

// Protocol functions - JSON based (legacy)
JsonObject *googlemessages_create_auth_message(const gchar *request_id, const gchar *token);
JsonObject *googlemessages_create_send_message_request(const gchar *conversation_id, const gchar *content, const gchar *tmp_id);
JsonObject *googlemessages_create_list_contacts_request(void);
JsonObject *googlemessages_create_list_conversations_request(gint64 count);

// Response parsing functions
GoogleMessagesContact *googlemessages_parse_contact(JsonObject *contact_obj);
GoogleMessagesMessage *googlemessages_parse_message(JsonObject *message_obj);
GoogleMessagesConversation *googlemessages_parse_conversation(JsonObject *conv_obj);

// Memory management
void googlemessages_contact_free(GoogleMessagesContact *contact);
void googlemessages_message_free(GoogleMessagesMessage *message);
void googlemessages_conversation_free(GoogleMessagesConversation *conversation);

// Protocol communication
PurpleHttpConnection *googlemessages_send_request(GoogleMessagesAccount *gma, 
    GoogleMessagesActionType action, JsonObject *payload, 
    PurpleHttpCallback callback, gpointer user_data);

// Protocol communication - protobuf based  
PurpleHttpConnection *googlemessages_send_request_pb(GoogleMessagesAccount *gma, GoogleMessagesActionType action, 
    ProtobufCMessage *payload, PurpleHttpCallback callback, gpointer user_data);

// Protocol communication - pblite based (Google Messages compatible)
PurpleHttpConnection *googlemessages_send_request_pblite(GoogleMessagesAccount *gma, GoogleMessagesActionType action, 
    ProtobufCMessage *payload, PurpleHttpCallback callback, gpointer user_data);

// Protobuf callback functions
void googlemessages_get_contacts_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data);
void googlemessages_get_conversations_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data);
void googlemessages_send_message_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data);

// SignInGaia protobuf functions
JsonArray *googlemessages_create_signin_gaia_request_pblite(const gchar *request_id, const gchar *device_id, const gchar *network, const guchar *some_data, gsize some_data_len);
void googlemessages_gaia_signin_get_token_pb(GoogleMessagesAccount *gma);
void googlemessages_gaia_signin_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data);

// HTTP and authentication
void googlemessages_set_auth_headers(GoogleMessagesAccount *gma, PurpleHttpRequest *request);
PurpleHttpConnection *googlemessages_api_request(GoogleMessagesAccount *gma, const gchar *endpoint, const gchar *postdata, PurpleHttpCallback callback, gpointer user_data);

#endif /*_GOOGLEMESSAGES_PROTO_H_*/
