// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// The host loads VeroScriptJson. A closed table selects concrete classes; it never loads a type by input name.
@ JsonConverter(type = "AnimalJson") @ JsonFactory(type = "AnimalJson") class Animal
{
public:
	int id = 1;
	virtual string voice() = 0;
};
class Cat : public Animal
{
public:
	int lives = 9;
	Animal next = nullptr;
	string voice() override
	{
		return "cat";
	}
};
class Dog : public Animal
{
public:
	string name = "dog";
	string voice() override
	{
		return "dog";
	}
};
class UnknownCat : public Cat
{
};
@ JsonPolymorphic(base = "Animal", discriminator = "kind", payload = "value", variants = (cat = "Cat", dog = (type = "Dog", tag = "good-dog"))) class AnimalJson
{
};
int main()
{
	Animal original = Cat();
	VS::Json::value wire = VS::Json::converter<Animal>::write(ref original);
	if (wire.get("kind").as_string() != "cat" || wire.get("value").get("lives").as_int64() != 9) return 1;
	Animal restored = VS::Json::converter<Animal>::read(wire);
	if (restored.voice() != "cat" || cast<Cat>(restored).lives != 9) return 2;
	VS::Json::schema schema = VS::Json::compile_schema(VS::Json::converter<Animal>::schema());
	if (!schema.is_valid(wire) || !schema.is_valid(VS::Json::from_null())) return 3;
	VS::Json::error error = VS::Json::error();
	Animal before = restored;
	if (VS::Json::converter<Animal>::try_read(VS::Json::parse("{\"kind\":\"missing\",\"value\":{}}"), ref restored, ref error) || restored != before || error.instance_pointer() != "/kind") return 4;
	if (VS::Json::converter<Animal>::try_read(VS::Json::parse("{\"kind\":\"cat\",\"value\":null}"), ref restored, ref error) || restored != before || error.instance_pointer() != "/value") return 5;
	Cat recursive = Cat();
	recursive.next = Dog();
	original = recursive;
	wire = VS::Json::converter<Animal>::write(ref original);
	if (!schema.is_valid(wire) || wire.get("value").get("next").get("kind").as_string() != "good-dog") return 6;
	recursive.next = recursive;
	VS::Json::value saved = wire;
	if (VS::Json::converter<Animal>::try_write(ref original, ref wire, ref error) || error.code() == 0 || !wire.equals(saved)) return 7;
	recursive.next = nullptr;
	original = UnknownCat();
	if (VS::Json::converter<Animal>::try_write(ref original, ref wire, ref error) || !wire.equals(saved)) return 8;
	original = nullptr;
	if (VS::Json::converter<Animal>::write(ref original).kind() != 0 || VS::Json::converter<Animal>::read(VS::Json::from_null()) != nullptr) return 9;
	return 0;
}
