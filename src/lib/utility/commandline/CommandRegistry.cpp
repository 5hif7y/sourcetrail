#include "CommandRegistry.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace commandline
{
RowWriter::RowWriter(std::ostream& out, bool json): m_out(out), m_json(json) {}

std::string RowWriter::jsonEscape(const std::string& text)
{
	std::string result;
	result.reserve(text.size() + 2);
	for (const char c: text)
	{
		switch (c)
		{
		case '"':
			result += "\\\"";
			break;
		case '\\':
			result += "\\\\";
			break;
		case '\n':
			result += "\\n";
			break;
		case '\r':
			result += "\\r";
			break;
		case '\t':
			result += "\\t";
			break;
		case '\b':
			result += "\\b";
			break;
		case '\f':
			result += "\\f";
			break;
		default:
			if (static_cast<unsigned char>(c) < 0x20)
			{
				char buffer[8];
				std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned char>(c));
				result += buffer;
			}
			else
			{
				// UTF-8 bytes pass through: JSON text is UTF-8.
				result += c;
			}
		}
	}
	return result;
}

void RowWriter::write(const Row& row)
{
	if (m_json)
	{
		m_out << '{';
		for (size_t i = 0; i < row.size(); i++)
		{
			const Field& field = row[i];
			if (i > 0)
			{
				m_out << ", ";
			}
			m_out << '"' << jsonEscape(field.key) << "\": ";
			if (field.number && !field.value.empty())
			{
				m_out << field.value;
			}
			else if (field.number)
			{
				m_out << "null";
			}
			else
			{
				m_out << '"' << jsonEscape(field.value) << '"';
			}
		}
		m_out << "}\n";
		return;
	}

	bool first = true;
	for (size_t i = 0; i < row.size(); i++)
	{
		if (!first)
		{
			m_out << " | ";
		}
		first = false;

		// "file" and "line" make one "file:line" column, empty when there is no file.
		if (row[i].key == "file" && i + 1 < row.size() && row[i + 1].key == "line")
		{
			if (!row[i].value.empty())
			{
				m_out << row[i].value << ':' << row[i + 1].value;
			}
			i++;
			continue;
		}
		m_out << row[i].value;
	}
	m_out << '\n';
}

void RowWriter::write(const std::vector<Row>& rows)
{
	for (const Row& row: rows)
	{
		write(row);
	}
}

void CommandRegistry::addCommand(CommandPtr command)
{
	if (command)
	{
		m_commands.push_back(std::move(command));
	}
}

bool CommandRegistry::removeCommand(const CommandPtr& command)
{
	auto it = std::find(m_commands.begin(), m_commands.end(), command);
	if (it == m_commands.end())
	{
		return false;
	}
	m_commands.erase(it);
	return true;
}

CommandPtr CommandRegistry::find(const std::string& name) const
{
	// The last one registered wins, so a plugin can replace a command.
	for (auto it = m_commands.rbegin(); it != m_commands.rend(); ++it)
	{
		if ((*it)->name == name)
		{
			return *it;
		}
	}
	return nullptr;
}

std::vector<CommandPtr> CommandRegistry::commands() const
{
	return m_commands;
}

CommandRegistry& commandRegistry()
{
	static CommandRegistry* registry = new CommandRegistry();
	return *registry;
}

std::vector<std::string> ParsedArguments::all(const std::string& name) const
{
	std::vector<std::string> values;
	for (const auto& [key, value]: options)
	{
		if (key == name)
		{
			values.push_back(value);
		}
	}
	return values;
}

std::string ParsedArguments::get(const std::string& name, const std::string& fallback) const
{
	for (auto it = options.rbegin(); it != options.rend(); ++it)
	{
		if (it->first == name)
		{
			return it->second;
		}
	}
	return fallback;
}

bool ParsedArguments::has(const std::string& name) const
{
	for (const auto& option: options)
	{
		if (option.first == name)
		{
			return true;
		}
	}
	return false;
}

bool parseArguments(
	const std::vector<std::string>& arguments,
	const std::vector<std::string>& valueOptions,
	const std::vector<std::string>& flagOptions,
	ParsedArguments& result,
	std::string& error)
{
	auto contains = [](const std::vector<std::string>& list, const std::string& value) {
		return std::find(list.begin(), list.end(), value) != list.end();
	};

	bool onlyPositional = false;
	for (size_t i = 0; i < arguments.size(); i++)
	{
		const std::string& argument = arguments[i];
		if (onlyPositional || argument.size() < 2 || argument[0] != '-' ||
			(argument[1] != '-' && argument != "-h"))
		{
			result.positional.push_back(argument);
			continue;
		}
		if (argument == "--")
		{
			onlyPositional = true;
			continue;
		}
		if (argument == "--json")
		{
			result.json = true;
			continue;
		}
		if (argument == "--help" || argument == "-h")
		{
			result.help = true;
			continue;
		}

		std::string name = argument.substr(2);
		std::string value;
		bool hasValue = false;
		const size_t equals = name.find('=');
		if (equals != std::string::npos)
		{
			value = name.substr(equals + 1);
			name = name.substr(0, equals);
			hasValue = true;
		}

		if (contains(flagOptions, name))
		{
			if (hasValue)
			{
				error = "--" + name + " takes no value";
				return false;
			}
			result.options.emplace_back(name, "");
		}
		else if (contains(valueOptions, name))
		{
			if (!hasValue)
			{
				if (i + 1 >= arguments.size())
				{
					error = "--" + name + " needs a value";
					return false;
				}
				value = arguments[++i];
			}
			result.options.emplace_back(name, value);
		}
		else
		{
			error = "unknown option: " + argument;
			return false;
		}
	}
	return true;
}
}	 // namespace commandline
