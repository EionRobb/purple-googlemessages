/*
 * GoogleMessages Protocol Implementation
 * Copyright (c) 2025 Eion Robb
 */

#include "googlemessages_proto.h"
#include "libgooglemessages.h"
#include <glib.h>
#include <json-glib/json-glib.h>

JsonObject *
googlemessages_create_auth_message(const gchar *request_id, const gchar *token)
{
    JsonObject *auth = json_object_new();
    
    if (request_id) {
        json_object_set_string_member(auth, "requestID", request_id);
    }
    if (token) {
        json_object_set_string_member(auth, "tachyonAuthToken", token);
    }
    
    return auth;
}

JsonObject *
googlemessages_create_send_message_request(const gchar *conversation_id, const gchar *content, const gchar *tmp_id)
{
    JsonObject *request = json_object_new();
    JsonObject *payload = json_object_new();
    JsonObject *payload_content = json_object_new();
    JsonObject *message_content = json_object_new();
    JsonObject *message_info = json_object_new();
    JsonArray *message_info_array = json_array_new();
    
    // Create message content
    json_object_set_string_member(message_content, "content", content);
    json_object_set_object_member(message_info, "messageContent", message_content);
    json_array_add_object_element(message_info_array, message_info);
    
    // Create payload content
    json_object_set_object_member(payload_content, "messageContent", json_object_ref(message_content));
    
    // Create payload
    json_object_set_string_member(payload, "tmpID", tmp_id);
    json_object_set_object_member(payload, "messagePayloadContent", payload_content);
    json_object_set_string_member(payload, "conversationID", conversation_id);
    json_object_set_array_member(payload, "messageInfo", message_info_array);
    
    // Create main request
    json_object_set_string_member(request, "conversationID", conversation_id);
    json_object_set_object_member(request, "messagePayload", payload);
    json_object_set_string_member(request, "tmpID", tmp_id);
    
    return request;
}

JsonObject *
googlemessages_create_list_contacts_request(void)
{
    JsonObject *request = json_object_new();
    
    json_object_set_int_member(request, "i1", 1);
    json_object_set_int_member(request, "i2", 350);
    json_object_set_int_member(request, "i3", 50);
    
    return request;
}

JsonObject *
googlemessages_create_list_conversations_request(gint64 count)
{
    JsonObject *request = json_object_new();
    
    json_object_set_int_member(request, "count", count);
    
    return request;
}

GoogleMessagesContact *
googlemessages_parse_contact(JsonObject *contact_obj)
{
    GoogleMessagesContact *contact;
    JsonObject *number_obj;
    
    if (!contact_obj) {
        return NULL;
    }
    
    contact = g_new0(GoogleMessagesContact, 1);
    
    if (json_object_has_member(contact_obj, "participantID")) {
        contact->participant_id = g_strdup(json_object_get_string_member(contact_obj, "participantID"));
    }
    
    if (json_object_has_member(contact_obj, "name")) {
        contact->name = g_strdup(json_object_get_string_member(contact_obj, "name"));
    }
    
    if (json_object_has_member(contact_obj, "avatarHexColor")) {
        contact->avatar_hex_color = g_strdup(json_object_get_string_member(contact_obj, "avatarHexColor"));
    }
    
    if (json_object_has_member(contact_obj, "contactID")) {
        contact->contact_id = g_strdup(json_object_get_string_member(contact_obj, "contactID"));
    }
    
    if (json_object_has_member(contact_obj, "unknownBool")) {
        contact->unknown_bool = json_object_get_boolean_member(contact_obj, "unknownBool");
    }
    
    if (json_object_has_member(contact_obj, "number")) {
        number_obj = json_object_get_object_member(contact_obj, "number");
        
        if (json_object_has_member(number_obj, "number")) {
            contact->phone_number = g_strdup(json_object_get_string_member(number_obj, "number"));
        }
        
        if (json_object_has_member(number_obj, "formattedNumber")) {
            contact->formatted_number = g_strdup(json_object_get_string_member(number_obj, "formattedNumber"));
        }
    }
    
    return contact;
}

GoogleMessagesMessage *
googlemessages_parse_message(JsonObject *message_obj)
{
    GoogleMessagesMessage *message;
    JsonArray *message_info_array;
    JsonObject *message_info;
    JsonObject *message_content;
    
    if (!message_obj) {
        return NULL;
    }
    
    message = g_new0(GoogleMessagesMessage, 1);
    
    if (json_object_has_member(message_obj, "messageID")) {
        message->message_id = g_strdup(json_object_get_string_member(message_obj, "messageID"));
    }
    
    if (json_object_has_member(message_obj, "conversationID")) {
        message->conversation_id = g_strdup(json_object_get_string_member(message_obj, "conversationID"));
    }
    
    if (json_object_has_member(message_obj, "participantID")) {
        message->participant_id = g_strdup(json_object_get_string_member(message_obj, "participantID"));
    }
    
    if (json_object_has_member(message_obj, "tmpID")) {
        message->tmp_id = g_strdup(json_object_get_string_member(message_obj, "tmpID"));
    }
    
    if (json_object_has_member(message_obj, "subject")) {
        message->subject = g_strdup(json_object_get_string_member(message_obj, "subject"));
    }
    
    if (json_object_has_member(message_obj, "timestamp")) {
        message->timestamp = json_object_get_int_member(message_obj, "timestamp");
    }
    
    if (json_object_has_member(message_obj, "msgType")) {
        message->msg_type = (GoogleMessagesMessageType)json_object_get_int_member(message_obj, "msgType");
    }
    
    if (json_object_has_member(message_obj, "messageStatus")) {
        message->status = (GoogleMessagesMessageStatus)json_object_get_int_member(message_obj, "messageStatus");
    }
    
    if (json_object_has_member(message_obj, "type")) {
        message->type = json_object_get_int_member(message_obj, "type");
    }
    
    // Parse message content from messageInfo array
    if (json_object_has_member(message_obj, "messageInfo")) {
        message_info_array = json_object_get_array_member(message_obj, "messageInfo");
        
        if (json_array_get_length(message_info_array) > 0) {
            message_info = json_array_get_object_element(message_info_array, 0);
            
            if (json_object_has_member(message_info, "messageContent")) {
                message_content = json_object_get_object_member(message_info, "messageContent");
                
                if (json_object_has_member(message_content, "content")) {
                    message->content = g_strdup(json_object_get_string_member(message_content, "content"));
                }
            }
        }
    }
    
    return message;
}

GoogleMessagesConversation *
googlemessages_parse_conversation(JsonObject *conv_obj)
{
    GoogleMessagesConversation *conversation;
    JsonArray *participants_array;
    
    if (!conv_obj) {
        return NULL;
    }
    
    conversation = g_new0(GoogleMessagesConversation, 1);
    conversation->participants = g_ptr_array_new_with_free_func(g_free);
    
    if (json_object_has_member(conv_obj, "conversationID")) {
        conversation->conversation_id = g_strdup(json_object_get_string_member(conv_obj, "conversationID"));
    }
    
    if (json_object_has_member(conv_obj, "name")) {
        conversation->name = g_strdup(json_object_get_string_member(conv_obj, "name"));
    }
    
    if (json_object_has_member(conv_obj, "lastMessageTimestamp")) {
        conversation->last_message_timestamp = json_object_get_int_member(conv_obj, "lastMessageTimestamp");
    }
    
    if (json_object_has_member(conv_obj, "isGroupConversation")) {
        conversation->is_group_conversation = json_object_get_boolean_member(conv_obj, "isGroupConversation");
    }
      if (json_object_has_member(conv_obj, "participants")) {
        participants_array = json_object_get_array_member(conv_obj, "participants");
        
        guint i;
        for (i = 0; i < json_array_get_length(participants_array); i++) {
            JsonObject *participant = json_array_get_object_element(participants_array, i);
            
            if (json_object_has_member(participant, "participantID")) {
                const gchar *participant_id = json_object_get_string_member(participant, "participantID");
                g_ptr_array_add(conversation->participants, g_strdup(participant_id));
            }
        }
    }
    
    return conversation;
}

void
googlemessages_contact_free(GoogleMessagesContact *contact)
{
    if (!contact) return;
    
    g_free(contact->participant_id);
    g_free(contact->name);
    g_free(contact->phone_number);
    g_free(contact->formatted_number);
    g_free(contact->avatar_hex_color);
    g_free(contact->contact_id);
    g_free(contact);
}

void
googlemessages_message_free(GoogleMessagesMessage *message)
{
    if (!message) return;
    
    g_free(message->message_id);
    g_free(message->conversation_id);
    g_free(message->participant_id);
    g_free(message->content);
    g_free(message->tmp_id);
    g_free(message->subject);
    g_free(message);
}

void
googlemessages_conversation_free(GoogleMessagesConversation *conversation)
{
    if (!conversation) return;
    
    g_free(conversation->conversation_id);
    g_free(conversation->name);
    g_ptr_array_unref(conversation->participants);
    g_free(conversation);
}

PurpleHttpConnection *
googlemessages_send_request(GoogleMessagesAccount *gma, GoogleMessagesActionType action, 
    JsonObject *payload, PurpleHttpCallback callback, gpointer user_data)
{
    PurpleHttpRequest *request;
    PurpleHttpConnection *connection;
    JsonGenerator *generator;
    JsonNode *root;
    gchar *url, *postdata, *action_str;    // Map action type to RPC-style endpoint
    switch (action) {
        case GM_ACTION_LIST_CONTACTS:
            action_str = "ListContacts";
            break;
        case GM_ACTION_LIST_CONVERSATIONS:
            action_str = "ListConversations";
            break;
        case GM_ACTION_SEND_MESSAGE:
            action_str = "SendMessage";
            break;
        case GM_ACTION_GET_CONVERSATION:
            action_str = "GetConversation";
            break;
        case GM_ACTION_LIST_MESSAGES:
            action_str = "ListMessages";
            break;
        case GM_ACTION_RECEIVE_MESSAGES:
            action_str = "ReceiveMessages";
            break;
        default:
            action_str = "Unknown";
            break;
    }
    
    // Select URL based on authentication type (like mautrix-gmessages)
    const gchar *sapisid = purple_account_get_string(gma->account, "cookie_sapisid", NULL);
    gboolean has_cookies = (sapisid && *sapisid);
    
    if (has_cookies) {
        // Use Google variant for cookie-based auth
        url = g_strdup_printf("%s%s/%s", GOOGLEMESSAGES_API_BASE_URL_GOOGLE, GOOGLEMESSAGES_MESSAGING_BASE, action_str);
    } else {
        // Use regular variant for token-based auth
        url = g_strdup_printf("%s%s/%s", GOOGLEMESSAGES_API_BASE_URL, GOOGLEMESSAGES_MESSAGING_BASE, action_str);
    }
    
    request = purple_http_request_new(url);
    purple_http_request_set_method(request, "POST");
    purple_http_request_set_keepalive_pool(request, gma->api_keepalive_pool);
    
    // Set headers
    purple_http_request_header_set(request, "User-Agent", GOOGLEMESSAGES_USER_AGENT);
    purple_http_request_header_set(request, "Content-Type", "application/json");
    purple_http_request_header_set(request, "Accept", "application/json");
    
    if (gma->auth_token) {
        gchar *auth_header = g_strdup_printf("Bearer %s", gma->auth_token);
        purple_http_request_header_set(request, "Authorization", auth_header);
        g_free(auth_header);
    }
    
    // Convert payload to JSON
    if (payload) {
        root = json_node_new(JSON_NODE_OBJECT);
        json_node_set_object(root, payload);
        
        generator = json_generator_new();
        json_generator_set_root(generator, root);
        postdata = json_generator_to_data(generator, NULL);
        
        purple_http_request_set_contents(request, postdata, -1);
        
        g_object_unref(generator);
        json_node_free(root);
        g_free(postdata);
    }
    
    connection = purple_http_request(gma->pc, request, callback, user_data);
    purple_http_request_unref(request);
    g_free(url);
    
    return connection;
}

// Protobuf-based message creation functions

Googlemessages__SendMessageRequest *
googlemessages_create_send_message_request_pb(const gchar *conversation_id, const gchar *content, const gchar *tmp_id)
{
    Googlemessages__SendMessageRequest *request;
    Googlemessages__MessagePayload *payload;
    Googlemessages__MessagePayloadContent *payload_content;
    Googlemessages__MessageContent *message_content;
    Googlemessages__MessageInfo *message_info;
    
    request = g_new0(Googlemessages__SendMessageRequest, 1);
    googlemessages__send_message_request__init(request);
    
    payload = g_new0(Googlemessages__MessagePayload, 1);
    googlemessages__message_payload__init(payload);
    
    payload_content = g_new0(Googlemessages__MessagePayloadContent, 1);
    googlemessages__message_payload_content__init(payload_content);
    
    message_content = g_new0(Googlemessages__MessageContent, 1);
    googlemessages__message_content__init(message_content);
    
    message_info = g_new0(Googlemessages__MessageInfo, 1);
    googlemessages__message_info__init(message_info);
    
    // Set message content
    message_content->content = g_strdup(content);
    message_info->messagecontent = message_content;
    
    // Set payload content
    payload_content->messagecontent = message_content;
    
    // Set payload
    payload->tmpid = g_strdup(tmp_id);
    payload->messagepayloadcontent = payload_content;
    payload->conversationid = g_strdup(conversation_id);
    payload->n_messageinfo = 1;
    payload->messageinfo = g_new(Googlemessages__MessageInfo *, 1);
    payload->messageinfo[0] = message_info;
    
    // Set request
    request->conversationid = g_strdup(conversation_id);
    request->messagepayload = payload;
    request->tmpid = g_strdup(tmp_id);
    
    return request;
}

Googlemessages__ListContactsRequest *
googlemessages_create_list_contacts_request_pb(void)
{
    Googlemessages__ListContactsRequest *request;
    
    request = g_new0(Googlemessages__ListContactsRequest, 1);
    googlemessages__list_contacts_request__init(request);
    
    request->has_i1 = TRUE;
    request->i1 = 1;
    request->has_i2 = TRUE;
    request->i2 = 350;
    request->has_i3 = TRUE;
    request->i3 = 50;
    
    return request;
}

Googlemessages__ListConversationsRequest *
googlemessages_create_list_conversations_request_pb(gint64 count)
{
    Googlemessages__ListConversationsRequest *request;
    
    request = g_new0(Googlemessages__ListConversationsRequest, 1);
    googlemessages__list_conversations_request__init(request);
    
    request->has_count = TRUE;
    request->count = count;
    
    return request;
}

// Protobuf parsing functions

GoogleMessagesContact *
googlemessages_parse_contact_pb(Googlemessages__Contact *contact_pb)
{
    GoogleMessagesContact *contact;
    
    if (!contact_pb) {
        return NULL;
    }
    
    contact = g_new0(GoogleMessagesContact, 1);
    
    if (contact_pb->participantid) {
        contact->participant_id = g_strdup(contact_pb->participantid);
    }
    
    if (contact_pb->name) {
        contact->name = g_strdup(contact_pb->name);
    }
    
    if (contact_pb->avatarhexcolor) {
        contact->avatar_hex_color = g_strdup(contact_pb->avatarhexcolor);
    }
    
    if (contact_pb->contactid) {
        contact->contact_id = g_strdup(contact_pb->contactid);
    }
    
    if (contact_pb->has_unknownbool) {
        contact->unknown_bool = contact_pb->unknownbool;
    }
    
    if (contact_pb->number) {
        if (contact_pb->number->number) {
            contact->phone_number = g_strdup(contact_pb->number->number);
        }
        
        if (contact_pb->number->formattednumber) {
            contact->formatted_number = g_strdup(contact_pb->number->formattednumber);
        }
    }
    
    return contact;
}

GoogleMessagesMessage *
googlemessages_parse_message_pb(Googlemessages__Message *message_pb)
{
    GoogleMessagesMessage *message;
    
    if (!message_pb) {
        return NULL;
    }
    
    message = g_new0(GoogleMessagesMessage, 1);
    
    if (message_pb->messageid) {
        message->message_id = g_strdup(message_pb->messageid);
    }
    
    if (message_pb->conversationid) {
        message->conversation_id = g_strdup(message_pb->conversationid);
    }
    
    if (message_pb->participantid) {
        message->participant_id = g_strdup(message_pb->participantid);
    }
    
    if (message_pb->tmpid) {
        message->tmp_id = g_strdup(message_pb->tmpid);
    }
    
    if (message_pb->subject) {
        message->subject = g_strdup(message_pb->subject);
    }
    
    if (message_pb->has_timestamp) {
        message->timestamp = message_pb->timestamp;
    }
    
    if (message_pb->has_msgtype) {
        message->msg_type = (GoogleMessagesMessageType)message_pb->msgtype;
    }
    
    if (message_pb->has_messagestatus) {
        message->status = (GoogleMessagesMessageStatus)message_pb->messagestatus;
    }
    
    if (message_pb->has_type) {
        message->type = message_pb->type;
    }
    
    // Parse message content from messageInfo array
    if (message_pb->n_messageinfo > 0 && message_pb->messageinfo[0]) {
        Googlemessages__MessageInfo *msg_info = message_pb->messageinfo[0];
        
        if (msg_info->messagecontent && msg_info->messagecontent->content) {
            message->content = g_strdup(msg_info->messagecontent->content);
        }
    }
    
    return message;
}

GoogleMessagesConversation *
googlemessages_parse_conversation_pb(Googlemessages__Conversation *conv_pb)
{
    GoogleMessagesConversation *conversation;
    
    if (!conv_pb) {
        return NULL;
    }
    
    conversation = g_new0(GoogleMessagesConversation, 1);
    conversation->participants = g_ptr_array_new_with_free_func(g_free);
    
    if (conv_pb->conversationid) {
        conversation->conversation_id = g_strdup(conv_pb->conversationid);
    }
    
    if (conv_pb->name) {
        conversation->name = g_strdup(conv_pb->name);
    }
    
    if (conv_pb->has_lastmessagetimestamp) {
        conversation->last_message_timestamp = conv_pb->lastmessagetimestamp;
    }
    
    if (conv_pb->has_isgroupconversation) {
        conversation->is_group_conversation = conv_pb->isgroupconversation;
    }    // Parse participants
    size_t i;
    for (i = 0; i < conv_pb->n_participants; i++) {
        if (conv_pb->participants[i] && conv_pb->participants[i]->participantid) {
            g_ptr_array_add(conversation->participants, 
                g_strdup(conv_pb->participants[i]->participantid));
        }
    }
    
    return conversation;
}

// Processing functions for protobuf-parsed data
void
googlemessages_process_conversation_pb(GoogleMessagesAccount *gma, GoogleMessagesConversation *conversation)
{
    if (!gma || !conversation || !conversation->conversation_id) {
        return;
    }
    
    purple_debug_info("googlemessages", "Processing protobuf conversation: %s\n", 
        conversation->conversation_id);
    
    // For now, this is a simple wrapper that will call the existing conversation processing
    // We can expand this later with protobuf-specific logic
    
    // Store conversation in account's conversation hash table
    if (gma->conversations) {
        // If conversation already exists, update it
        GoogleMessagesConversation *existing = g_hash_table_lookup(gma->conversations, conversation->conversation_id);
        if (existing) {
            googlemessages_conversation_free(existing);
        }
        
        // Create a copy of the conversation for storage
        GoogleMessagesConversation *conv_copy = g_new0(GoogleMessagesConversation, 1);
        conv_copy->conversation_id = g_strdup(conversation->conversation_id);
        conv_copy->name = conversation->name ? g_strdup(conversation->name) : NULL;
        conv_copy->last_message_timestamp = conversation->last_message_timestamp;
        conv_copy->is_group_conversation = conversation->is_group_conversation;
        conv_copy->participants = g_ptr_array_new_with_free_func(g_free);
          // Copy participants
        guint i;
        for (i = 0; i < conversation->participants->len; i++) {
            gchar *participant_id = g_ptr_array_index(conversation->participants, i);
            g_ptr_array_add(conv_copy->participants, g_strdup(participant_id));
        }
        
        g_hash_table_insert(gma->conversations, g_strdup(conversation->conversation_id), conv_copy);
    }
      // Create or update the Purple conversation/chat
    if (conversation->is_group_conversation) {
        // Handle group conversations
        PurpleConversation *purple_conv = purple_find_chat(gma->pc, g_str_hash(conversation->conversation_id));
        
        if (!purple_conv) {
            purple_serv_got_joined_chat(gma->pc, g_str_hash(conversation->conversation_id), 
                conversation->conversation_id);
            purple_conv = purple_find_chat(gma->pc, g_str_hash(conversation->conversation_id));
        }
        
        if (purple_conv && conversation->name) {
            purple_conversation_set_title(purple_conv, conversation->name);
        }
    } else {        // Handle 1-on-1 conversations - just ensure we know about the contact
        if (conversation->participants && conversation->participants->len > 0) {
            guint i;
            for (i = 0; i < conversation->participants->len; i++) {
                gchar *participant_id = g_ptr_array_index(conversation->participants, i);
                if (participant_id && strcmp(participant_id, gma->self_participant_id) != 0) {
                    // This is the other participant in the conversation
                    purple_debug_info("googlemessages", "Found 1-on-1 conversation with %s\n", participant_id);
                    break;
                }
            }
        }
    }
}

// Protobuf-based request sending function

PurpleHttpConnection *
googlemessages_send_request_pb(GoogleMessagesAccount *gma, GoogleMessagesActionType action, 
    ProtobufCMessage *payload, PurpleHttpCallback callback, gpointer user_data)
{
    PurpleHttpRequest *request;
    PurpleHttpConnection *connection;
    gchar *url, *action_str;
    guint8 *postdata;
    size_t postdata_len;
    
    // Map action type to RPC-style endpoint
    switch (action) {
        case GM_ACTION_LIST_CONTACTS:
            action_str = "ListContacts";
            break;
        case GM_ACTION_LIST_CONVERSATIONS:
            action_str = "ListConversations";
            break;
        case GM_ACTION_SEND_MESSAGE:
            action_str = "SendMessage";
            break;
        case GM_ACTION_GET_CONVERSATION:
            action_str = "GetConversation";
            break;
        case GM_ACTION_LIST_MESSAGES:
            action_str = "ListMessages";
            break;
        case GM_ACTION_RECEIVE_MESSAGES:
            action_str = "ReceiveMessages";
            break;
        default:
            action_str = "Unknown";
            break;
    }
    
    // Select URL based on authentication type (like mautrix-gmessages)
    const gchar *sapisid = purple_account_get_string(gma->account, "cookie_sapisid", NULL);
    gboolean has_cookies = (sapisid && *sapisid);
    
    if (has_cookies) {
        // Use Google variant for cookie-based auth
        url = g_strdup_printf("%s%s/%s", GOOGLEMESSAGES_API_BASE_URL_GOOGLE, GOOGLEMESSAGES_MESSAGING_BASE, action_str);
    } else {
        // Use regular variant for token-based auth
        url = g_strdup_printf("%s%s/%s", GOOGLEMESSAGES_API_BASE_URL, GOOGLEMESSAGES_MESSAGING_BASE, action_str);
    }
    
    request = purple_http_request_new(url);
    purple_http_request_set_method(request, "POST");
    purple_http_request_set_keepalive_pool(request, gma->api_keepalive_pool);
    
    // Set headers
    purple_http_request_header_set(request, "User-Agent", GOOGLEMESSAGES_USER_AGENT);
    purple_http_request_header_set(request, "Content-Type", "application/x-protobuf");
    purple_http_request_header_set(request, "Accept", "application/x-protobuf");
    
    if (gma->auth_token) {
        gchar *auth_header = g_strdup_printf("Bearer %s", gma->auth_token);
        purple_http_request_header_set(request, "Authorization", auth_header);
        g_free(auth_header);
    }
    
    // Convert payload to protobuf binary
    if (payload) {
        postdata_len = protobuf_c_message_get_packed_size(payload);
        postdata = g_new0(uint8_t, postdata_len);
        protobuf_c_message_pack(payload, postdata);
        
        purple_http_request_set_contents(request, (gchar *)postdata, postdata_len);
        g_free(postdata);
    }
    
    connection = purple_http_request(gma->pc, request, callback, user_data);
    purple_http_request_unref(request);
    g_free(url);
    
    return connection;
}

// PBLITE-based request sending function (like googlechat)

PurpleHttpConnection *
googlemessages_send_request_pblite(GoogleMessagesAccount *gma, GoogleMessagesActionType action, 
    ProtobufCMessage *payload, PurpleHttpCallback callback, gpointer user_data)
{
    PurpleHttpRequest *request;
    PurpleHttpConnection *connection;
    JsonArray *pblite_array;
    JsonNode *root;
    JsonGenerator *generator;
    gchar *url, *action_str, *postdata;
    
    // Map action type to RPC-style endpoint
    switch (action) {
        case GM_ACTION_LIST_CONTACTS:
            action_str = "ListContacts";
            break;
        case GM_ACTION_LIST_CONVERSATIONS:
            action_str = "ListConversations";
            break;
        case GM_ACTION_SEND_MESSAGE:
            action_str = "SendMessage";
            break;
        case GM_ACTION_GET_CONVERSATION:
            action_str = "GetConversation";
            break;
        case GM_ACTION_LIST_MESSAGES:
            action_str = "ListMessages";
            break;
        case GM_ACTION_RECEIVE_MESSAGES:
            action_str = "ReceiveMessages";
            break;
        default:
            action_str = "Unknown";
            break;
    }
    
    // Select URL based on authentication type (like mautrix-gmessages)
    const gchar *sapisid = purple_account_get_string(gma->account, "cookie_sapisid", NULL);
    gboolean has_cookies = (sapisid && *sapisid);
    
    if (has_cookies) {
        // Use Google variant for cookie-based auth with protojson
        url = g_strdup_printf("%s%s/%s?alt=protojson", GOOGLEMESSAGES_API_BASE_URL_GOOGLE, GOOGLEMESSAGES_MESSAGING_BASE, action_str);
    } else {
        // Use regular variant for token-based auth with protojson  
        url = g_strdup_printf("%s%s/%s?alt=protojson", GOOGLEMESSAGES_API_BASE_URL, GOOGLEMESSAGES_MESSAGING_BASE, action_str);
    }
    
    request = purple_http_request_new(url);
    purple_http_request_set_method(request, "POST");
    purple_http_request_set_keepalive_pool(request, gma->api_keepalive_pool);
    
    // Set headers
    purple_http_request_header_set(request, "User-Agent", GOOGLEMESSAGES_USER_AGENT);
    purple_http_request_header_set(request, "Content-Type", "application/json+protobuf");
    purple_http_request_header_set(request, "Accept", "application/json+protobuf");
    
    if (gma->auth_token) {
        gchar *auth_header = g_strdup_printf("Bearer %s", gma->auth_token);
        purple_http_request_header_set(request, "Authorization", auth_header);
        g_free(auth_header);
    }
    
    // Convert payload to pblite JSON array
    if (payload) {
        pblite_array = pblite_encode(payload);
        root = json_node_new(JSON_NODE_ARRAY);
        json_node_set_array(root, pblite_array);
        
        generator = json_generator_new();
        json_generator_set_root(generator, root);
        postdata = json_generator_to_data(generator, NULL);
        
        purple_http_request_set_contents(request, postdata, -1);
        
        g_object_unref(generator);
        json_node_free(root);
        g_free(postdata);
    }
    
    connection = purple_http_request(gma->pc, request, callback, user_data);
    purple_http_request_unref(request);
    g_free(url);
    
    return connection;
}

// Protobuf memory management

void
googlemessages_free_send_message_request_pb(Googlemessages__SendMessageRequest *request)
{
    if (!request) return;
    
    if (request->messagepayload) {        if (request->messagepayload->messageinfo) {
            size_t i;
            for (i = 0; i < request->messagepayload->n_messageinfo; i++) {
                if (request->messagepayload->messageinfo[i]) {
                    if (request->messagepayload->messageinfo[i]->messagecontent) {
                        g_free(request->messagepayload->messageinfo[i]->messagecontent->content);
                        g_free(request->messagepayload->messageinfo[i]->messagecontent);
                    }
                    g_free(request->messagepayload->messageinfo[i]);
                }
            }
            g_free(request->messagepayload->messageinfo);
        }
        
        if (request->messagepayload->messagepayloadcontent) {
            // Note: we don't free messagecontent here as it's shared with messageinfo
            g_free(request->messagepayload->messagepayloadcontent);
        }
        
        g_free(request->messagepayload->tmpid);
        g_free(request->messagepayload->conversationid);
        g_free(request->messagepayload->participantid);
        g_free(request->messagepayload);
    }
    
    g_free(request->conversationid);
    g_free(request->tmpid);
    g_free(request);
}

void
googlemessages_free_list_contacts_request_pb(Googlemessages__ListContactsRequest *request)
{
    if (request) {
        g_free(request);
    }
}

void
googlemessages_free_list_conversations_request_pb(Googlemessages__ListConversationsRequest *request)
{
    if (request) {
        g_free(request);
    }
}

// Protobuf response parsing functions

static void
googlemessages_parse_pblite_response(const gchar *response_data, gsize response_len, ProtobufCMessage *response_message)
{
    JsonArray *response_array;
    gchar *tidied_json;
    
    if (!response_data || !response_message) {
        return;
    }
    
    // Clean up the JSON first (handle Google's quirky JSON format)
    tidied_json = googlechat_json_tidy_blank_arrays(response_data);
    
    // Parse as JSON array  
    response_array = json_decode_array(tidied_json, response_len);
    if (response_array) {
        // Decode pblite array into protobuf message
        const gchar *first_element = json_array_get_string_element(response_array, 0);
        gboolean ignore_first = (first_element != NULL);
        
        pblite_decode(response_message, response_array, ignore_first);
        
        if (ignore_first) {
            purple_debug_info("googlemessages", "Response type: %s\n", first_element);
        }
        
        json_array_unref(response_array);
    }
    
    g_free(tidied_json);
}

// Callback for contacts list response  
void
googlemessages_get_contacts_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data)
{
    GoogleMessagesAccount *gma = user_data;
    const gchar *response_data;
    gsize response_len;
    Googlemessages__ListContactsResponse *contacts_response;
    
    if (!purple_http_response_is_successful(response)) {
        purple_debug_error("googlemessages", "Failed to get contacts: %s\n",
            purple_http_response_get_error(response));
        return;
    }
    
    response_data = purple_http_response_get_data(response, &response_len);
    if (!response_data) {
        purple_debug_error("googlemessages", "No response data for contacts\n");
        return;
    }
    
    contacts_response = g_new0(Googlemessages__ListContactsResponse, 1);
    googlemessages__list_contacts_response__init(contacts_response);
    
    googlemessages_parse_pblite_response(response_data, response_len, 
        (ProtobufCMessage *)contacts_response);
      // Process contacts
    if (contacts_response->n_contacts > 0) {
        size_t i;
        for (i = 0; i < contacts_response->n_contacts; i++) {
            GoogleMessagesContact *contact = googlemessages_parse_contact_pb(contacts_response->contacts[i]);
            
            if (contact && contact->participant_id) {
                googlemessages_process_contact(gma, contact->participant_id, 
                    contact->name, contact->phone_number);
                googlemessages_contact_free(contact);
            }
        }
    }
    
    // Free protobuf response (using generated free function)
    googlemessages__list_contacts_response__free_unpacked(contacts_response, NULL);
}

// Callback for conversations list response
void
googlemessages_get_conversations_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data)
{
    GoogleMessagesAccount *gma = user_data;
    const gchar *response_data;
    gsize response_len;
    Googlemessages__ListConversationsResponse *conversations_response;
    
    if (!purple_http_response_is_successful(response)) {
        purple_debug_error("googlemessages", "Failed to get conversations: %s\n",
            purple_http_response_get_error(response));
        return;
    }
    
    response_data = purple_http_response_get_data(response, &response_len);
    if (!response_data) {
        purple_debug_error("googlemessages", "No response data for conversations\n");
        return;
    }
    
    conversations_response = g_new0(Googlemessages__ListConversationsResponse, 1);
    googlemessages__list_conversations_response__init(conversations_response);
    
    googlemessages_parse_pblite_response(response_data, response_len, 
        (ProtobufCMessage *)conversations_response);
      // Process conversations
    if (conversations_response->n_conversations > 0) {
        size_t i;
        for (i = 0; i < conversations_response->n_conversations; i++) {
            GoogleMessagesConversation *conversation = googlemessages_parse_conversation_pb(conversations_response->conversations[i]);
              if (conversation && conversation->conversation_id) {
                googlemessages_process_conversation_pb(gma, conversation);
                googlemessages_conversation_free(conversation);
            }
        }
    }
    
    // Free protobuf response
    googlemessages__list_conversations_response__free_unpacked(conversations_response, NULL);
}

// Callback for send message response
void
googlemessages_send_message_pb_cb(PurpleHttpConnection *connection, PurpleHttpResponse *response, gpointer user_data)
{
    const gchar *response_data;
    gsize response_len;
    Googlemessages__SendMessageResponse *send_response;
    
    if (!purple_http_response_is_successful(response)) {
        purple_debug_error("googlemessages", "Failed to send message: %s\n",
            purple_http_response_get_error(response));
        return;
    }
    
    response_data = purple_http_response_get_data(response, &response_len);
    if (!response_data) {
        purple_debug_warning("googlemessages", "No response data for send message\n");
        return;
    }
    
    send_response = g_new0(Googlemessages__SendMessageResponse, 1);
    googlemessages__send_message_response__init(send_response);
    
    googlemessages_parse_pblite_response(response_data, response_len, 
        (ProtobufCMessage *)send_response);
    
    if (send_response->has_status) {
        purple_debug_info("googlemessages", "Send message status: %d\n", send_response->status);
        
        if (send_response->status != GOOGLEMESSAGES__SEND_MESSAGE_RESPONSE__STATUS__SUCCESS) {
            purple_debug_error("googlemessages", "Message send failed with status: %d\n", send_response->status);
        }
    }
    
    // Free protobuf response
    googlemessages__send_message_response__free_unpacked(send_response, NULL);
}

// Protobuf-based SignInGaia implementation (matching golang gmessages format)
JsonArray *
googlemessages_create_signin_gaia_request_pblite(const gchar *request_id, const gchar *device_id, const gchar *network, const guchar *some_data, gsize some_data_len)
{
    JsonArray *main_array = json_array_new();
    JsonArray *auth_message = json_array_new();
    JsonArray *inner = json_array_new();
    JsonArray *device_id_inner = json_array_new();
    JsonArray *version_inner = json_array_new();

    json_array_add_null_element(version_inner);
    json_array_add_null_element(version_inner);
    json_array_add_int_element(version_inner, 2025); // year
    json_array_add_int_element(version_inner, 8); // month
    json_array_add_int_element(version_inner, 22); // day
    json_array_add_null_element(version_inner);
    json_array_add_int_element(version_inner, 4);
    json_array_add_null_element(version_inner);
    json_array_add_int_element(version_inner, 6);

    // Create AuthMessage (field 1) - corresponds to gmproto.AuthMessage
    // AuthMessage structure: [requestID, network, configVersion]
    json_array_add_string_element(auth_message, request_id ? request_id : "");     // requestID
    json_array_add_string_element(auth_message, network ? network : "");          // network
    json_array_add_string_element(auth_message, "GDitto");                     // configVersion
    json_array_add_null_element(auth_message);
    json_array_add_null_element(auth_message);
    json_array_add_null_element(auth_message);
    json_array_add_array_element(auth_message, version_inner);          // field 7: version (empty for now)

    // Create DeviceID inner structure (field 1 of Inner)
    json_array_add_int_element(device_id_inner, 3);                              // unknownInt1
    json_array_add_string_element(device_id_inner, device_id ? device_id : "");  // deviceID

    // Create Inner structure (field 2)
    json_array_add_array_element(inner, device_id_inner);                        // field 1: deviceID
    
    // Create main SignInGaiaRequest structure
    json_array_add_array_element(main_array, auth_message);                      // field 1: authMessage
    json_array_add_array_element(main_array, inner);                            // field 2: inner
    json_array_add_int_element(main_array, 0);                                  // field 3: unknownInt3
    json_array_add_string_element(main_array, "GDitto");                        // field 4: configVersion

    return main_array;
}

void
googlemessages_gaia_signin_get_token_pb(GoogleMessagesAccount *gma)
{
    PurpleHttpRequest *request;
    JsonArray *pblite_array;
    JsonGenerator *generator;
    JsonNode *root;
    gchar *request_id;
    gchar *device_id_str;
    gchar *postdata;
    const gchar *network = "https://instantmessaging-pa.googleapis.com";
    
    purple_debug_info("googlemessages", "Getting Gaia signin token (protobuf)\n");
    
    // Generate UUID-style request ID and device ID (like libgm)
    request_id = g_strdup_printf("%08x-%04x-%04x-%04x-%012x", 
        g_random_int(), g_random_int() & 0xFFFF, 
        (g_random_int() & 0x0FFF) | 0x4000,  // Version 4 UUID
        (g_random_int() & 0x3FFF) | 0x8000,  // Variant bits
        g_random_int());
    
    device_id_str = g_strdup_printf("messages-web-%s", gma->device_id);
    
    // Create protobuf SignInGaiaRequest in pblite format
    // For now, use dummy data for someData field (in real implementation, this would be public key)
    const guchar dummy_data[] = {0x00, 0x01, 0x02, 0x03};
    pblite_array = googlemessages_create_signin_gaia_request_pblite(request_id, device_id_str, network, 
                                                                    dummy_data, sizeof(dummy_data));
    
    // Convert pblite array to JSON string
    generator = json_generator_new();
    root = json_node_new(JSON_NODE_ARRAY);
    json_node_set_array(root, pblite_array);
    json_generator_set_root(generator, root);
    postdata = json_generator_to_data(generator, NULL);
    
    purple_debug_info("googlemessages", "Gaia signin request (pblite): %s\n", postdata);
    
    // Create HTTP request to Google's SignInGaia endpoint
    request = purple_http_request_new("https://instantmessaging-pa.clients6.google.com/$rpc/google.internal.communications.instantmessaging.v1.Registration/SignInGaia");
    purple_http_request_set_keepalive_pool(request, gma->api_keepalive_pool);
    purple_http_request_set_method(request, "POST");
    purple_http_request_set_contents(request, postdata, -1);
    
    // Set authentication headers with cookies
    googlemessages_set_auth_headers(gma, request);
    // Use pblite content type (like golang gmessages)
    purple_http_request_header_set(request, "Content-Type", "application/json+protobuf");    // Send the request
    purple_http_request(gma->pc, request, googlemessages_gaia_signin_pb_cb, gma);
    
    // Cleanup
    purple_http_request_unref(request);
    g_free(request_id);
    g_free(device_id_str);
    g_free(postdata);
    json_node_free(root);
    g_object_unref(generator);
    json_array_unref(pblite_array);
}

void
googlemessages_gaia_signin_pb_cb(PurpleHttpConnection *http_conn, PurpleHttpResponse *response, gpointer user_data)
{
    GoogleMessagesAccount *gma = user_data;
    const gchar *response_str;
    gsize response_len;
    JsonParser *parser;
    JsonNode *root;
    JsonArray *response_array;
    GError *err = NULL;
    
    response_str = purple_http_response_get_data(response, &response_len);
    
    if (purple_http_response_get_code(response) != 200) {
        purple_debug_error("googlemessages", "SignInGaia failed with code %d: %s\n", 
                          purple_http_response_get_code(response), response_str);
        googlemessages_gaia_pairing_failed(gma, _("Failed to sign in to Google Messages"));
        return;
    }
    
    purple_debug_info("googlemessages", "SignInGaia response (pblite): %s\n", response_str);
    
    // Parse pblite response
    parser = json_parser_new();
    if (!json_parser_load_from_data(parser, response_str, response_len, &err)) {
        purple_debug_error("googlemessages", "Failed to parse SignInGaia response: %s\n", err->message);
        g_error_free(err);
        g_object_unref(parser);
        googlemessages_gaia_pairing_failed(gma, _("Invalid response from Google Messages"));
        return;
    }
    
    root = json_parser_get_root(parser);
    if (!JSON_NODE_HOLDS_ARRAY(root)) {
        purple_debug_error("googlemessages", "SignInGaia response is not an array\n");
        g_object_unref(parser);
        googlemessages_gaia_pairing_failed(gma, _("Invalid response format from Google Messages"));
        return;
    }
    
    response_array = json_node_get_array(root);
    
    // Parse SignInGaiaResponse pblite format
    // Expected structure: [header, maybeBrowserUUID, deviceData, tokenData]
    if (json_array_get_length(response_array) >= 4) {
        JsonNode *token_data_node = json_array_get_element(response_array, 3);
        
        if (token_data_node && JSON_NODE_HOLDS_ARRAY(token_data_node)) {
            JsonArray *token_data = json_node_get_array(token_data_node);
            
            // Extract tachyon auth token from tokenData array
            if (json_array_get_length(token_data) >= 2) {
                JsonNode *auth_token_node = json_array_get_element(token_data, 1);
                if (auth_token_node && JSON_NODE_HOLDS_VALUE(auth_token_node)) {
                    const gchar *auth_token = json_node_get_string(auth_token_node);
                    if (auth_token && *auth_token) {
                        g_free(gma->auth_token);
                        gma->auth_token = g_strdup(auth_token);
                        purple_account_set_string(gma->account, "auth_token", gma->auth_token);
                        purple_debug_info("googlemessages", "Updated tachyon auth token from protobuf response\n");
                    }
                }
            }
        }
        
        // Extract device data for pairing session
        JsonNode *device_data_node = json_array_get_element(response_array, 2);
        if (device_data_node && JSON_NODE_HOLDS_ARRAY(device_data_node)) {
            // Process device data similar to JSON implementation
            // For now, complete the authentication with the token we got
            purple_debug_info("googlemessages", "Google Gaia protobuf setup complete, proceeding with auth\n");            // Switch to protobuf mode and continue with authentication
            gma->last_message_timestamp = time(NULL) * 1000;
            
            // Use simplified auth completion
            purple_connection_set_state(gma->pc, PURPLE_CONNECTION_CONNECTED);
            purple_connection_update_progress(gma->pc, _("Connected"), 3, 3);
            
            purple_connection_set_state(gma->pc, PURPLE_CONNECTION_CONNECTED);
            purple_connection_update_progress(gma->pc, _("Connected"), 3, 3);
        }
    }
    
    g_object_unref(parser);
}
