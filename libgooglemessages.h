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

#ifndef _LIBGOOGLEMESSAGES_H_
#define _LIBGOOGLEMESSAGES_H_

#include <purple.h>

#ifndef PURPLE_PLUGINS
#	define PURPLE_PLUGINS
#endif

#define PROTOBUF_C_UNPACK_ERROR(...) purple_debug_error("googlemessages-protobuf", __VA_ARGS__)

#include <json-glib/json-glib.h>
#include "purplecompat.h"
#include "googlemessages_proto.h"

// Forward declarations 
typedef struct _GoogleMessagesContact GoogleMessagesContact;
typedef struct _GoogleMessagesMessage GoogleMessagesMessage;
typedef struct _GoogleMessagesConversation GoogleMessagesConversation;
typedef enum _GoogleMessagesActionType GoogleMessagesActionType;

#define GOOGLEMESSAGES_PLUGIN_ID "prpl-googlemessages"
#define GOOGLEMESSAGES_PLUGIN_VERSION "0.1"

#define GOOGLEMESSAGES_BUFFER_DEFAULT_SIZE 4096

#ifdef ENABLE_NLS
#	define GETTEXT_PACKAGE "purple-googlemessages"
#	include <glib/gi18n-lib.h>
#	ifdef _WIN32
#		ifdef LOCALEDIR
#			unset LOCALEDIR
#		endif
extern const char *wpurple_locale_dir(void);
#		define LOCALEDIR  wpurple_locale_dir()
#	endif
#else
#	define _(a) (a)
#	define N_(a) (a)
#endif

// Google Messages protocol endpoints (based on mautrix-gmessages analysis)
#define GOOGLEMESSAGES_API_BASE_URL "https://instantmessaging-pa.googleapis.com"
#define GOOGLEMESSAGES_API_BASE_URL_GOOGLE "https://instantmessaging-pa.clients6.google.com"
#define GOOGLEMESSAGES_UPLOAD_BASE_URL "https://instantmessaging-upload-pa.googleapis.com"
#define GOOGLEMESSAGES_WEB_BASE_URL "https://messages.google.com/web"

// RPC-style endpoints (correct format)
#define GOOGLEMESSAGES_MESSAGING_BASE "/$rpc/google.internal.communications.instantmessaging.v1.Messaging"
#define GOOGLEMESSAGES_REGISTRATION_BASE "/$rpc/google.internal.communications.instantmessaging.v1.Registration"
#define GOOGLEMESSAGES_PAIRING_BASE "/$rpc/google.internal.communications.instantmessaging.v1.Pairing"

#define GOOGLEMESSAGES_ACTIVE_CLIENT_TIMEOUT 120

// QR code login constants
#define GOOGLEMESSAGES_QR_EXPIRY_TIME 30
#define GOOGLEMESSAGES_QR_MAX_ATTEMPTS 6

// QR code login structures
typedef struct {
	GoogleMessagesAccount *gma;
	PurpleConnection *pc;
	gchar *qr_code_url;
	gchar *pairing_key;
	guint timeout_handle;
	guint refresh_attempts;
	time_t qr_start_time;
	gboolean pairing_in_progress;
} GoogleMessagesQRLogin;

// Google Gaia pairing structures
typedef struct {
	gchar *reg_id;
	guint64 unknown_int;
	time_t last_seen;
} GoogleMessagesPrimaryDevice;

typedef struct {
	GoogleMessagesAccount *gma;
	gchar *pairing_uuid;
	gchar *dest_reg_id;
	gchar *emoji;
	time_t start_time;
	gboolean pairing_in_progress;
} GoogleMessagesGaiaPairing;

typedef struct {
	PurpleBuddy *buddy;
	gchar *participant_id;
	gchar *name;
	gchar *phone_number;
	gchar *avatar_url;
	gboolean is_self;
	time_t last_seen;
} GoogleMessagesBuddy;

// Participant structure (for enhanced conversation handling)
typedef struct {
	gchar *id;
	gchar *name;
	gchar *phone_number;
	gchar *avatar_url;
	gboolean is_self;
	time_t last_active;
} GoogleMessagesParticipant;

// Attachment structure
typedef struct {
	gchar *id;
	gchar *name;
	gchar *mime_type;
	gchar *url;
	gsize size;
} GoogleMessagesAttachment;

gboolean googlemessages_is_valid_id(const gchar *id);

// Connection functions
void googlemessages_login(PurpleAccount *account);
void googlemessages_close(PurpleConnection *pc);

// Message functions
int googlemessages_send_im(PurpleConnection *pc, const char *who, const char *message, PurpleMessageFlags flags);
int googlemessages_send_im_pb(PurpleConnection *pc, const char *who, const char *message, PurpleMessageFlags flags);
unsigned int googlemessages_send_typing(PurpleConnection *pc, const char *name, PurpleIMTypingState state);

// Buddy list functions
void googlemessages_get_contacts(GoogleMessagesAccount *gma);
void googlemessages_get_contacts_pb(GoogleMessagesAccount *gma);
void googlemessages_get_conversations_pb(GoogleMessagesAccount *gma, gint64 count);
void googlemessages_process_contact(GoogleMessagesAccount *gma, const gchar *participant_id, const gchar *name, const gchar *phone_number);

// Protocol functions
const char *googlemessages_list_icon(PurpleAccount *account, PurpleBuddy *buddy);
void googlemessages_tooltip_text(PurpleBuddy *buddy, PurpleNotifyUserInfo *user_info, gboolean full);
GList *googlemessages_status_types(PurpleAccount *account);
gchar *googlemessages_status_text(PurpleBuddy *buddy);
void googlemessages_buddy_free(PurpleBuddy *buddy);
gboolean googlemessages_offline_message(const PurpleBuddy *buddy);

// Long polling
void googlemessages_start_longpoll(GoogleMessagesAccount *gma);
void googlemessages_process_longpoll_data(GoogleMessagesAccount *gma, const gchar *data, gsize len);

// QR code login functions
void googlemessages_login_with_qr(PurpleAccount *account);
void googlemessages_qr_login_start(GoogleMessagesAccount *gma);
void googlemessages_qr_login_cleanup(GoogleMessagesQRLogin *qr_login);
void googlemessages_qr_login_display(GoogleMessagesAccount *gma, GoogleMessagesQRLogin *qr_login);
gboolean googlemessages_qr_login_timeout(gpointer data);
void googlemessages_qr_login_success(GoogleMessagesQRLogin *qr_login, const gchar *auth_data);
void googlemessages_qr_login_failed(GoogleMessagesQRLogin *qr_login, const gchar *error_message);

// Cookie-based authentication functions
void googlemessages_login_with_cookies(PurpleAccount *account);
void googlemessages_gaia_pairing_start(GoogleMessagesAccount *gma);
void googlemessages_gaia_signin_get_token(GoogleMessagesAccount *gma);
void googlemessages_gaia_setup_pairing_session(GoogleMessagesAccount *gma, JsonObject *signin_response);
void googlemessages_gaia_pairing_success(GoogleMessagesAccount *gma, const gchar *phone_id, const gchar *auth_data);
void googlemessages_gaia_pairing_failed(GoogleMessagesAccount *gma, const gchar *error_message);

// Enhanced conversation and message handling functions
void googlemessages_sync_conversations(GoogleMessagesAccount *gma, gboolean minimal_sync);
void googlemessages_process_conversation(GoogleMessagesAccount *gma, JsonObject *conv, const gchar *source);
void googlemessages_process_participant(GoogleMessagesAccount *gma, JsonObject *participant, const gchar *conv_id);
void googlemessages_handle_incoming_message(GoogleMessagesAccount *gma, JsonObject *message_data);
void googlemessages_handle_special_message(GoogleMessagesAccount *gma, JsonObject *message_data);
void googlemessages_request_conversation_messages(GoogleMessagesAccount *gma, const gchar *conv_id, const gchar *message_id, gint count);

// Enhanced event handlers
void googlemessages_handle_message_event(GoogleMessagesAccount *gma, JsonObject *event_data);
void googlemessages_handle_conversation_event(GoogleMessagesAccount *gma, JsonObject *event_data);
void googlemessages_handle_user_alert_event(GoogleMessagesAccount *gma, JsonObject *event_data);
void googlemessages_handle_typing_event(GoogleMessagesAccount *gma, JsonObject *event_data);
void googlemessages_handle_settings_event(GoogleMessagesAccount *gma, JsonObject *event_data);
void googlemessages_process_messages_from_longpoll(GoogleMessagesAccount *gma, JsonObject *obj);

// Message processing functions
void googlemessages_handle_message_status_update(GoogleMessagesAccount *gma, const gchar *message_id, JsonObject *status);
void googlemessages_process_message_info(GoogleMessagesAccount *gma, const gchar *conversation_id, 
    const gchar *participant_id, const gchar *message_id, gint64 timestamp, JsonArray *message_info);
void googlemessages_process_attachment(GoogleMessagesAccount *gma, const gchar *conversation_id,
    const gchar *participant_id, JsonObject *attachment);
void googlemessages_process_reaction(GoogleMessagesAccount *gma, const gchar *conversation_id,
    const gchar *participant_id, JsonObject *reaction);

// Utility functions
void googlemessages_handle_message_reactions(GoogleMessagesAccount *gma, JsonObject *message_data);
void googlemessages_handle_message_attachments(GoogleMessagesAccount *gma, JsonObject *message_data);
void googlemessages_handle_message_status(GoogleMessagesAccount *gma, JsonObject *message_data);

// Protocol generation functions for QR login
gchar* googlemessages_generate_qr_url(const gchar *pairing_key, const gchar *aes_key, const gchar *hmac_key);
void googlemessages_start_qr_pairing(GoogleMessagesAccount *gma);
void googlemessages_refresh_qr_code(GoogleMessagesQRLogin *qr_login);

#endif /*_LIBGOOGLEMESSAGES_H_*/
