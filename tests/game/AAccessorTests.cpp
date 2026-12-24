#include "game/AAccessor.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <memory>

using Toshi::TObject;
using Toshi::TPCString;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

class Unit : public TObject
{
public:
	void GetHealth(PPropertyValue& value) { value = PPropertyValue(m_iHealth); }
	void SetHealth(const PPropertyValue& value) { m_iHealth = value.GetInteger(); }
	void CanModifyHealth(bool& canDecrease, bool& canIncrease)
	{
		canDecrease = m_iHealth > 0;
		canIncrease = m_iHealth < 100;
	}
	void ModifyHealth(const PPropertyValue& value) { m_iHealth += value.GetInteger(); }

	void GetNeed(int* const indices, int count, PPropertyValue& value)
	{
		value = PPropertyValue(m_aNeeds[count == 2 ? indices[0] * 2 + indices[1] : indices[0]]);
	}
	void SetNeed(int* const indices, int, const PPropertyValue& value) { m_aNeeds[indices[0]] = value.GetInteger(); }
	void CanModifyNeed(int* const indices, int, bool& canDecrease, bool&) { canDecrease = indices[0] == 1; }
	void ModifyNeed(int* const indices, int, const PPropertyValue& value)
	{
		m_aNeeds[indices[0]] += value.GetInteger();
	}

	int m_iHealth = 50;
	int m_aNeeds[4] = {10, 11, 12, 13};
};

AAccessor* MakeHealthAccessor(const char* name)
{
	return new AAccessor(name, static_cast<AAccessor::GetMethod>(&Unit::GetHealth),
	                     static_cast<AAccessor::SetMethod>(&Unit::SetHealth),
	                     static_cast<AAccessor::CanModifyMethod>(&Unit::CanModifyHealth),
	                     static_cast<AAccessor::SetMethod>(&Unit::ModifyHealth));
}

} // namespace

TEST_SUITE("AAccessor")
{
	TEST_CASE("calls the object's functions")
	{
		Unit unit;
		PPropertyValue value;
		const std::unique_ptr<ABaseAccessor> health(MakeHealthAccessor("Health"));
		const std::unique_ptr<ABaseAccessor> clone(health->Clone());
		CHECK(clone->GetName().GetCString() == "Health");
		CHECK(clone->CallAccessGet(&unit, value));
		CHECK(value.GetInteger() == 50);
		CHECK(clone->CallAccessSet(&unit, PPropertyValue(90)));
		CHECK(clone->CallAccessModify(&unit, PPropertyValue(10)));
		CHECK(unit.m_iHealth == 100);
		bool canDecrease = false;
		bool canIncrease = true;
		CHECK(clone->CallAccessCanModify(&unit, canDecrease, canIncrease));
		CHECK(canDecrease);
		CHECK(!canIncrease);

		AAccessor nothing("Nothing", nullptr, nullptr, nullptr, nullptr);
		CHECK(!nothing.CallAccessGet(&unit, value));
		CHECK(!nothing.CallAccessSet(&unit, value));
		CHECK(!nothing.CallAccessCanModify(&unit, canDecrease, canIncrease));
		CHECK(!nothing.CallAccessModify(&unit, value));

		ABaseAccessor base("Base");
		CHECK(!base.CallAccessGet(&unit, value));
		CHECK(base.Clone() == nullptr);
	}

	TEST_CASE("passes indices")
	{
		Unit unit;
		PPropertyValue value;
		const auto get = static_cast<AIndexedAccessor::GetMethod>(&Unit::GetNeed);
		const auto set = static_cast<AIndexedAccessor::SetMethod>(&Unit::SetNeed);
		const auto canModify = static_cast<AIndexedAccessor::CanModifyMethod>(&Unit::CanModifyNeed);
		const auto modify = static_cast<AIndexedAccessor::SetMethod>(&Unit::ModifyNeed);
		int indices[] = {1, 1, 0, 0, 0};
		const AIndexedAccessor both("Need", indices, 2, get, set, canModify, modify);
		const std::unique_ptr<ABaseAccessor> clone(AIndexedAccessor(both).Clone());
		CHECK(clone->CallAccessGet(&unit, value));
		CHECK(value.GetInteger() == 13);

		AIndexedAccessor one("Need", 1, get, set, canModify, modify);
		CHECK(one.CallAccessSet(&unit, PPropertyValue(20)));
		CHECK(one.CallAccessModify(&unit, PPropertyValue(1)));
		CHECK(unit.m_aNeeds[1] == 21);
		bool canDecrease = false;
		bool canIncrease = false;
		CHECK(one.CallAccessCanModify(&unit, canDecrease, canIncrease));
		CHECK(canDecrease);

		// Only four fit.
		AIndexedAccessor many("Need", indices, 5, get, set, nullptr, nullptr);
		CHECK(many.CallAccessGet(&unit, value));
		CHECK(value.GetInteger() == 21);
		CHECK(!many.CallAccessModify(&unit, value));
	}

	TEST_CASE("tables")
	{
		AAccessorTable base;
		CHECK(base.IsEmpty());
		CHECK(base.FindAccessor(Name("Health")) == nullptr);
		ABaseAccessor* first = MakeHealthAccessor("Health");
		base.AddAccessor(first);
		base.AddAccessor("Age", nullptr, nullptr, nullptr, nullptr);
		base.AddAccessor("Health", nullptr, nullptr, nullptr, nullptr);
		CHECK(!base.IsEmpty());
		CHECK(base.FindAccessor(Name("Health")) == first);

		AAccessorTable table;
		table.Initialise(nullptr);
		CHECK(table.IsEmpty());
		table.AddAccessor("Weight", nullptr, nullptr, nullptr, nullptr);
		table.Initialise(&base);
		CHECK(table.FindAccessor(Name("Weight")) != nullptr);
		CHECK(table.FindAccessor(Name("Age")) != nullptr);
		CHECK(table.FindAccessor(Name("Health")) != first);
		CHECK(table.FindAccessor(Name("health")) == nullptr);
		AAccessorTable empty;
		table.Initialise(&empty);
		CHECK(table.IsEmpty());
	}

	TEST_CASE("collections")
	{
		Unit first;
		Unit second;
		second.m_iHealth = 100;
		AAccessorTable health;
		health.AddAccessor(MakeHealthAccessor("Health"));
		AAccessorTable other;
		other.AddAccessor(MakeHealthAccessor("Other"));
		other.AddAccessor(MakeHealthAccessor("Health"));

		AAccessorCollection collection;
		collection.AddTable(nullptr, &first);
		collection.AddTable(&health, &first);
		collection.AddTable(&other, &second);
		PPropertyValue value;
		CHECK(collection.AccessGet(Name("Health"), value)); // of the first table
		CHECK(value.GetInteger() == 50);
		CHECK(collection.AccessGet(Name("Other"), value));
		CHECK(value.GetInteger() == 100);
		CHECK(collection.AccessSet(Name("Health"), PPropertyValue(1)));
		CHECK(collection.AccessModify(Name("Health"), PPropertyValue(-1)));
		CHECK(first.m_iHealth == 0);
		CHECK(!collection.AccessSet(Name("Age"), value));
		bool canDecrease = false;
		bool canIncrease = false;
		CHECK(!collection.AccessCanModify(Name("Age"), canDecrease, canIncrease));
		CHECK(canDecrease);
		CHECK(canIncrease);
		CHECK(collection.AccessCanModify(Name("Health"), canDecrease, canIncrease));
		CHECK(!canDecrease);

		collection.Clear();
		CHECK(!collection.AccessGet(Name("Health"), value));
		for (int i = 0; i < 12; ++i) // only ten fit
			collection.AddTable(i < 10 ? &health : &other, &first);
		CHECK(!collection.AccessGet(Name("Other"), value));
	}
}
