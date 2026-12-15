/**
 * @file sys_mqtt_topic.h
 * @brief MQTT 3.1.1 topics and filters (4.7): their checks and the match of a topic to a filter, for the link's
 * channels.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Whether `topic` ends in a "/+" level ("a/b/+"): a publish topic whose last level is taken from the last message
 * in (its peer).
 * @param topic The topic to check, NUL-terminated.
 * @return true when it ends in "/+".
 */
bool sys_mqtt_topic_is_wild(const char *topic);

/**
 * @brief Whether `filter` is a subscribe filter: "+" only a whole level, "#" only the whole last level.
 * @param filter The filter to check, NUL-terminated.
 * @return true when the filter is valid.
 */
bool sys_mqtt_topic_filter_ok(const char *filter);

/**
 * @brief Whether `topic` is a channel's publish topic: no wildcard, but for a last level "+" after a "/".
 * @param topic The topic to check, NUL-terminated.
 * @return true when the topic is valid for publishing.
 */
bool sys_mqtt_topic_pub_ok(const char *topic);

/**
 * @brief Whether `topic` (`len` bytes, no NUL) matches `filter`: "+" one level, "#" the rest and the parent level, a
 * topic starting with "$" never by a wildcard first level.
 * @param filter        The subscribe filter.
 * @param topic         The topic to match.
 * @param len           Length of `topic` in bytes.
 * @param[out] out_level     Receives the level the filter's last "+" took (only when it has one).
 * @param[out] out_level_len Receives the length of that level; 0 when the filter has no "+".
 * @return true when the topic matches the filter.
 */
bool sys_mqtt_topic_matches(const char *filter, const char *topic, size_t len, const char **out_level,
                            size_t *out_level_len);
