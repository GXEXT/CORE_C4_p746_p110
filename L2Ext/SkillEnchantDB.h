#pragma once

#pragma pack(push, 8)
class  SkillEnchantInfo
{
public:
    int skill_id;                 // 0x00
    int new_enchant_skill_level;  // 0x04
    int org_skill_level;          // 0x08
    int enchant_skill_level;      // 0x0C
    int route_id;                 // 0x10
    int enchant_id;               // 0x14
    int exp;                      // 0x18
    int sp;                       // 0x1C

    BYTE item_need_blob[0x20];        // 0x20 - 0x3F
    BYTE item_num_needed_blob[0x20];  // 0x40 - 0x5F

    int probArr[5];               // 0x60 - 0x73
    int pad;                      // alineación a 8 bytes
};
#pragma pack(pop)

class CSkillEnchantDB
{
	public:

		// CSkillEnchantDB map doesn't use CSkillKey (fortunatelly),
		// but rather a pair of ints to store skill id and level
		typedef std::pair<int, int> EnchKey;

		struct EnchKeyLess
		{
			bool operator() (const EnchKey& left, const EnchKey& right) const
			{
				if (left.first < right.first) return true;
				if (left.first > right.first) return false;
				return left.second < right.second;
			}
		};

		typedef const std::map<EnchKey, SkillEnchantInfo*, EnchKeyLess> SkillEnchantMap;
		typedef SkillEnchantMap::const_iterator SkillEnchantIterator;

		// Calling Constructor
		CSkillEnchantDB(){};
		
		// Calling Destructor
		~CSkillEnchantDB(){};
	
		/* 0x00  */ void * p00;
		/* 0x08  */ void * p08;
		/* 0x10  */ void * p10;
		/* 0x18  */ void * p18;
		/* 0x20 */	SkillEnchantMap m_SkillEnchantInfo;
		/* 0x28 */	list<int> list_28;
		/* 0x38 */	list<int> list_38;

		static CSkillEnchantDB* Static();

		SkillEnchantInfo* GetSkillEnchantInfo(int nSkillId, int nLevel);
		int GetProbIndex(int nUserLevel);
		bool IsLearnableLevel(int nUserLevel);
};

extern CSkillEnchantDB g_SkillEnchantDB;