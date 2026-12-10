#pragma once

#include <functional.hpp>
#include <string>
#include <type_traits>
#include <vector>
#include <matjson.hpp>

namespace reverb::config {
    /// @brief Get the container for the configuration file.
    matjson::Value& getStorage();

    /// @brief Get the container for temporary storage.
    matjson::Value& getTempStorage();

    bool getFastBool(std::string_view key, bool defaultValue);
    void invalidateFastBool(std::string_view key);
    bool getFastTempBool(std::string_view key, bool defaultValue);
    void invalidateFastTempBool(std::string_view key);

    /// @brief Used internally to trigger callbacks for a value change
    void executeCallbacks(std::string_view name);

    /// @brief Clear cached values and run every delegate once. Call after
    /// replacing many keys in storage at once (settings import).
    void refreshLiveState();

    /// @brief Used internally to trigger callbacks for a value change in temporary storage
    void executeTempCallbacks(std::string_view name);

    /// @brief Load the configuration file.
    void load();

    /// @brief Save the configuration file.
    void save();

    /// @brief Save the configuration file as a profile, to be loaded later.
    /// @param profile Name of the profile to save.
    void saveProfile(std::string_view profile);

    /// @brief Load a configuration profile from profile name.
    /// @param profile Name of the profile to load.
    void loadProfile(std::string_view profile);

    /// @brief Delete a configuration profile.
    /// @param profile Name of the profile to delete.
    void deleteProfile(std::string_view profile);

    /// @brief Get a list of all configuration profiles.
    std::vector<std::string> getProfiles();

    /// @brief Check if a key exists in the configuration.
    /// @param key Key to check.
    /// @return True if the key exists in the configuration.
    bool has(std::string_view key);

    /// @brief Get a value by key from the configuration.
    /// @tparam T Type of the value to get.
    /// @param key Key to get the value from.
    /// @param defaultValue Default value to return if the key does not exist.
    /// @return Value from the configuration or the default value if the key does not exist.
    /// @brief Cached numeric read. Returns false when the key is missing or
    /// not a number. Invalidated together with the bool cache.
    bool getFastNumber(std::string_view key, double& out);

    template<typename T>
    T get(std::string_view key, T const& defaultValue) {
        // The config object is a flat list searched by name, so every read
        // used to compare against every stored key (~400). Features read
        // speeds, sizes and percentages every frame, so numbers are cached
        // like bools. 64-bit ints stay uncached to keep their full precision.
        if constexpr (std::is_same_v<T, double> || std::is_same_v<T, float> || std::is_same_v<T, int>) {
            double value = 0.0;
            if (!getFastNumber(key, value)) return defaultValue;
            return static_cast<T>(value);
        }
        auto res = getStorage().get(key);
        if (!res) return defaultValue;
        auto valueRes = res.unwrap().as<T>();
        if (!valueRes) return defaultValue;
        return std::move(valueRes).unwrap();
    }

    template<>
    inline bool get<bool>(std::string_view key, bool const& defaultValue) {
        return getFastBool(key, defaultValue);
    }

    /// @brief Get a value by key from the configuration.
    /// @note If the key does not exist, it will throw an exception.
    /// @tparam T Type of the value to get.
    /// @param key Key to get the value from.
    /// @return Value from the configuration.
    template<typename T>
    geode::Result<T> get(std::string_view key) {
        return getStorage()[key].as<T>().mapErr([&] -> std::string {
            return fmt::format("Failed to get key '{}'", key);
        });
    }

    /// @brief Set a value by key in the configuration.
    /// @tparam T Type of the value to set.
    /// @param key Key to set the value to.
    /// @param value Value to set.
    template<typename T>
    void set(std::string_view key, T value) {
        getStorage().set(key, std::move(value));
        invalidateFastBool(key);
        executeCallbacks(key);
    }

    /// @brief Erase a key from the configuration.
    /// @param key Key to erase.
    void erase(std::string_view key);

    /// @brief Get the type of value by key in the configuration.
    /// @param key Key to get the type of.
    /// @return Type of the value.
    matjson::Type getType(std::string_view key);

    /// @brief Check if the value is of the specified type.
    /// @tparam T Type to check.
    /// @param key Key to check.
    /// @return True if the value is of the specified type.
    template<typename T>
    bool is(std::string_view key) {
        if (!has(key))
            return false;

        auto type = getType(key);
        if constexpr (std::is_same_v<T, std::string>) {
            return type == matjson::Type::String;
        } else if constexpr (std::is_same_v<T, bool>) {
            return type == matjson::Type::Bool;
        } else if constexpr (std::is_same_v<T, int>) {
            return type == matjson::Type::Number;
        } else if constexpr (std::is_same_v<T, float>) {
            return type == matjson::Type::Number;
        }

        return false;
    }

    /// @brief Set a value by key in the configuration if the key does not exist.
    /// @tparam T Type of the value to set.
    /// @param key Key to set the value to.
    /// @param value Value to set.
    template<typename T>
    void setIfEmpty(std::string_view key, T value) {
        if (!has(key)) set(key, std::move(value));
    }

    /// @brief Registers a delegate which is called when a specific value in config is changed
    /// @param key Key of the value which should have a delegate
    /// @param callback Callback to call when value is changed
    /// @param first If true, the delegate will be added to the front of the list
    void addDelegate(std::string_view key, Function<void()>&& callback, bool first = false);

    /// @brief Registers a delegate which is called when a specific value in temp is changed
    /// @param key Key of the value which should have a delegate
    /// @param callback Callback to call when value is changed
    /// @param first If true, the delegate will be added to the front of the list
    void addTempDelegate(std::string_view key, Function<void()>&& callback, bool first = false);

    /// @brief Check if a key exists in the temporary storage.
    /// @param key Key to check.
    /// @return True if the key exists in the temporary storage.
    inline bool hasTemp(std::string_view key);

    /// @brief Get a value by key from the temporary storage.
    /// @tparam T Type of the value to get.
    /// @param key Key to get the value from.
    /// @param defaultValue Default value to return if the key does not exist.
    /// @return Value from the temporary storage or the default value if the key does not exist.
    template<typename T>
    T getTemp(std::string_view key, T const& defaultValue) {
        auto res = getTempStorage().get(key);
        if (!res) return defaultValue;
        auto valueRes = res.unwrap().as<T>();
        if (!valueRes) return defaultValue;
        return std::move(valueRes).unwrap();
    }

    template<>
    inline bool getTemp<bool>(std::string_view key, bool const& defaultValue) {
        return getFastTempBool(key, defaultValue);
    }

    /// @brief Get a value by key from the temporary storage.
    /// @note If the key does not exist, it will throw an exception.
    /// @tparam T Type of the value to get.
    /// @param key Key to get the value from.
    /// @return Value from the temporary storage.
    template<typename T>
    geode::Result<T> getTemp(std::string_view key) {
        return getTempStorage()[key].as<T>().mapErr([&] -> std::string {
            return fmt::format("Failed to get key '{}'", key);
        });
    }

    /// @brief Set a value by key in the temporary storage.
    /// @tparam T Type of the value to set.
    /// @param key Key to set the value to.
    /// @param value Value to set.
    template<typename T>
    void setTemp(std::string_view key, T value) {
        getTempStorage().set(key, std::move(value));
        invalidateFastTempBool(key);
        executeTempCallbacks(key);
    }

    namespace __impl {
        template <size_t N>
        struct Key {
            char data[N];
            explicit(false) constexpr Key(char const* str) { std::copy_n(str, N, data); }
            constexpr operator std::string_view() const { return {data, N}; }
        };

        template <size_t N>
        Key(char const (&)[N]) -> Key<N - 1>;
    }

    /// @brief Cached version of get function to avoid multiple lookups.
    template <__impl::Key key, typename T>
    T get(T const& defaultValue = T{}) {
        // Remember the call site's default. The refresh used to fall back to
        // T{} (0, false, black), so a removed key (settings import, reset)
        // turned e.g. Physics Bypass into 0 TPS instead of its 240 default.
        static T const fallback = defaultValue;
        static T value = (addDelegate(key, [] {
            value = get<T>(key, fallback);
        }, true), get<T>(key, defaultValue));
        return value;
    }

    /// @brief Cached version of getTemp function to avoid multiple lookups.
    template <__impl::Key key, typename T>
    T getTemp(T const& defaultValue = T{}) {
        static T const fallback = defaultValue;
        static T value = (addTempDelegate(key, [] {
            value = getTemp<T>(key, fallback);
        }, true), getTemp<T>(key, defaultValue));
        return value;
    }
}
