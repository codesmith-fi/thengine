#include "TerrariumStorage.h"
#include "TerrariumHabitat.h"
#include "WorldCamera.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>

using namespace ottiaiset;
#define CHECK(e) do { if (!(e)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #e); std::exit(1); } } while (false)

int main() {
    Ecosystem world;
    world.reset(123, 20);
    const auto original = world.critters().front();
    Terrarium collection;
    using Add = Terrarium::AddStatus;
    Specimen s{123, original, 12.5, true};
    s.critter.parentA = 70;
    s.critter.parentB = 71;
    s.critter.assisted = true;
    s.critter.generation = 4;
    s.critter.children = 8;
    CHECK(collection.collect(s).status == Add::Added);
    CHECK(world.critters().size() == 20 && world.critters().front().genes == original.genes);
    CHECK(collection.collect(s).status == Add::Duplicate);
    CHECK(collection.size() == 1 && collection.at(0).collectionId == 1);
    auto invalid = s;
    invalid.critter.genes[0] = std::numeric_limits<float>::quiet_NaN();
    CHECK(collection.collect(invalid).status == Add::Invalid);
    invalid = s; invalid.critter.dead = true;
    CHECK(collection.collect(invalid).status == Add::Invalid);
    invalid = s; invalid.critter.id = 0;
    CHECK(collection.collect(invalid).status == Add::Invalid);
    auto divergent = s;
    divergent.critter.genes[0] = 1.0f - s.critter.genes[0];
    CHECK(collection.collect(divergent).status == Add::Added);
    auto otherWorld = s; otherWorld.seed++;
    CHECK(collection.collect(otherWorld).status == Add::Added);

    world.reset(456, 0);
    CHECK(world.critters().empty() && collection.size() == 3);
    CHECK(collection.at(0).critter.genes == original.genes);
    CHECK(collection.at(0).critter.body.legPairs == original.body.legPairs);
    CHECK(!collection.remove(9));
    CHECK(collection.remove(1) && collection.size() == 2 && collection.at(1).seed == 124 && collection.at(1).collectionId == 3);
    for (std::size_t n = collection.size(); n < Terrarium::kCapacity; ++n) {
        auto next = s; next.seed = std::numeric_limits<std::uint64_t>::max() - n;
        CHECK(collection.collect(next).status == Add::Added);
    }
    CHECK(collection.size() == Terrarium::kCapacity);
    auto extra = s; extra.seed = 789;
    CHECK(collection.collect(extra).status == Add::Full);
    CHECK(collection.collect(s).status == Add::Duplicate);

    const auto saved = collection.serialize();
    CHECK(saved.size() <= Terrarium::kMaxSaveBytes);
    Terrarium loaded;
    CHECK(loaded.deserialize(saved));
    CHECK(loaded.size() == collection.size() && loaded.serialize() == saved);
    const auto& c = loaded.at(0);
    CHECK(c.seed == 123 && c.wet && c.collectedAt == 12.5);
    CHECK(c.critter.id == original.id && c.critter.genes == original.genes);
    CHECK(c.critter.parentA == 70 && c.critter.parentB == 71 && c.critter.assisted);
    CHECK(c.critter.generation == 4 && c.critter.children == 8);
    CHECK(loaded.deserialize("OTTIAISET_TERRARIUM 6\n0\n").status == Terrarium::DecodeStatus::UnsupportedVersion);
    CHECK(!loaded.deserialize("OTTIAISET_TERRARIUM 1\n65\n"));
    CHECK(!loaded.deserialize(saved.substr(0, saved.size()/2)));
    CHECK(!loaded.deserialize(saved + "unexpected"));
    CHECK(!loaded.deserialize(std::string(Terrarium::kMaxSaveBytes + 1, 'x')));
    CHECK(loaded.serialize() == saved); // failed load is transactional
    CHECK(loaded.deserialize("OTTIAISET_TERRARIUM 2\n0 -1\n").status == Terrarium::DecodeStatus::Invalid);

    // Frozen V1 fixture (before stable specimen IDs were introduced).
    const std::string legacy = "OTTIAISET_TERRARIUM 1\n2\n"
        "123 7 3 2 4 5 1 11.5 24.25 1 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1 0 0.1 0.2 0.3 0.4 0.5 0.6\n"
        "456 8 0 0 0 0 0 2 3 0 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5 0.5\n";
    const auto migrated = loaded.deserialize(legacy);
    CHECK(migrated && migrated.sourceVersion == 1 && loaded.size() == 2);
    CHECK(loaded.at(0).collectionId == 1 && loaded.at(1).collectionId == 2);
    CHECK(loaded.at(0).seed == 123 && loaded.at(0).critter.id == 7 && loaded.at(0).critter.parentB == 5);
    CHECK(loaded.at(0).critter.genes[0] == 0.1f && loaded.at(0).collectedAt == 24.25 && loaded.at(0).wet);
    CHECK(loaded.at(1).seed == 456 && loaded.at(1).critter.genes[16] == 0.5f);
    CHECK(loaded.remove(0));
    CHECK(loaded.collect(s).status == Add::Added && loaded.at(1).collectionId == 3);
    Terrarium migratedReload;
    CHECK(migratedReload.deserialize(loaded.serialize()));
    CHECK(migratedReload.at(0).collectionId == 2 && migratedReload.at(1).collectionId == 3);
    CHECK(migratedReload.remove(1));
    CHECK(migratedReload.collect(s).status == Add::Added && migratedReload.at(1).collectionId == 4);

    const std::string v2 = "OTTIAISET_TERRARIUM 2\n1 12\n"
        "11 123 7 3 2 4 5 1 11.5 24.25 1 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1 0 0.1 0.2 0.3 0.4 0.5 0.6\n";
    CHECK(loaded.deserialize(v2).sourceVersion==2);
    CHECK(loaded.size()==1 && loaded.at(0).collectionId==11 && loaded.at(0).name.empty());
    CHECK(loaded.rename(0," Pierumato "));
    CHECK(loaded.at(0).name.view()=="Pierumato");
    CHECK(loaded.rename(0,"Öttiäinen"));
    CHECK(!loaded.rename(0,"Bad\nName"));
    CHECK(!loaded.rename(0,std::string(25,'x')));
    CHECK(migratedReload.deserialize(loaded.serialize()));
    CHECK(migratedReload.at(0).name.view()=="Öttiäinen" && migratedReload.at(0).collectionId==11);
    CHECK(migratedReload.rename(0,"") && migratedReload.at(0).name.empty());
    SpecimenName draft;
    CHECK(draft.assign("Öä")); draft.popBack(); CHECK(draft.view()=="Ö");
    CHECK(draft.append("ttiäinen") && draft.view()=="Öttiäinen");
    const std::string v3 = "OTTIAISET_TERRARIUM 3\n1 12\n"
        "11 123 7 3 2 4 5 1 11.5 24.25 1 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1 0 0.1 0.2 0.3 0.4 0.5 0.6 50696572756d61746f\n";
    CHECK(loaded.deserialize(v3).sourceVersion==3);
    CHECK(loaded.at(0).name.view()=="Pierumato" && loaded.at(0).collectionId==11);
    CHECK(!loaded.at(0).critter.inheritanceKnown && loaded.at(0).critter.parentA==4);
    CHECK(loaded.at(0).ancestors[0].id==0);
    // Frozen V4 fixture with a named specimen, attribution and one archived parent.
    const std::string v4 = "OTTIAISET_TERRARIUM 4\n1 12\n"
        "11 123 7 3 2 4 5 1 11.5 24.25 1 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1 0 0.1 0.2 0.3 0.4 0.5 0.6 50696572756d61746f 1 2 4 "
        "4 0 0 0 0 0 0 0 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1 0 0.1 0.2 0.3 0.4 0.5 0.6 0 0 0 0 0\n";
    CHECK(loaded.deserialize(v4).sourceVersion==4);
    CHECK(loaded.at(0).name.view()=="Pierumato" && loaded.at(0).collectionId==11);
    CHECK(loaded.at(0).critter.inheritanceKnown && loaded.at(0).critter.fromB==2 && loaded.at(0).ancestors[0].id==4);
    CHECK(loaded.lighting()==TerrariumLighting{});
    TerrariumLighting custom=loaded.lighting();
    custom.count=4;custom.colors={4,3,2,1};custom.nextColor=0;custom.flares=false;
    CHECK(loaded.setLighting(custom));
    CHECK(!loaded.setLighting(custom));
    auto invalidLighting=custom;invalidLighting.colors[3]=5;
    CHECK(!loaded.setLighting(invalidLighting));
    const auto customSave=loaded.serialize();
    CHECK(migratedReload.deserialize(customSave) && migratedReload.lighting()==custom);
    CHECK(migratedReload.at(0).name.view()=="Pierumato" && migratedReload.at(0).ancestors[0].id==4);
    for(const char* config:{"LIGHTS 5 0 1 0 1 2 3","LIGHTS 2 5 1 0 1 2 3",
                            "LIGHTS 2 0 2 0 1 2 3","LIGHTS 2 0 1 0 1 2 5",
                            "LIGHTS -1 0 1 0 1 2 3","LIGHTS 2 0 1 0 1"}) {
        CHECK(!migratedReload.deserialize(std::string("OTTIAISET_TERRARIUM 5\n0 1\n")+config+"\n"));
        CHECK(migratedReload.serialize()==customSave);
    }
    // Zero lights is a valid choice, including an otherwise empty collection.
    Terrarium emptyLit;
    auto dark=custom;dark.count=0;
    CHECK(emptyLit.setLighting(dark));
    Terrarium darkReload;
    CHECK(darkReload.deserialize(emptyLit.serialize()) && darkReload.lighting()==dark && darkReload.size()==0);

    // A full collection of two-generation trees fits the bounded save and
    // remains intact across a world reset and serialization.
    Terrarium pedigrees;
    Specimen family=s;
    family.critter.inheritanceKnown=true;
    family.critter.fromB=1u<<kLegs;
    family.critter.mutations=1u<<kHue;
    for(std::size_t i=0;i<6;++i) {
        auto& a=family.ancestors[i];
        a.id=i<2?70+i:80+i;
        a.genes=original.genes;
        a.generation=i<2?3:2;
        if(i<2) {a.parentA=82+2*i;a.parentB=83+2*i;a.inheritanceKnown=true;}
    }
    for(std::size_t i=0;i<Terrarium::kCapacity;++i) {
        family.seed=10000+i;
        CHECK(pedigrees.collect(family).status==Add::Added);
    }
    CHECK(pedigrees.rename(0,"Plörösuikkeli"));
    auto familySave=pedigrees.serialize();
    CHECK(familySave.size()<Terrarium::kMaxSaveBytes);
    Terrarium restoredFamily;
    CHECK(restoredFamily.deserialize(familySave));
    CHECK(restoredFamily.serialize()==familySave && restoredFamily.at(0).name.view()=="Plörösuikkeli");
    CHECK(restoredFamily.at(0).ancestors[5].id==85);
    CHECK(restoredFamily.at(0).critter.fromB==(1u<<kLegs));
    family.ancestors[0].id=999;
    CHECK(restoredFamily.collect(family).status==Add::Invalid);
    // All habitat actions use protected copies. Friendly fire defaults off.
    TerrariumHabitat habitat;
    Terrarium pair;
    auto hunter=s; hunter.critter.genes[kDiet]=1; hunter.seed=777;
    auto prey=s; prey.critter.genes[kDiet]=0; prey.seed=778;
    CHECK(pair.collect(hunter).status==Add::Added && pair.collect(prey).status==Add::Added);
    CHECK(pair.rename(0,"Pierumato") && pair.rename(1,"Iivana Julma"));
    const auto protectedSave=pair.serialize();
    habitat.reset(pair);
    for(int i=0;i<2400;++i) habitat.step(.05f);
    CHECK(habitat.active()==2 && !habitat.chaos() && habitat.logSize()==0);
    habitat.toggleChaos();
    for(int i=0;i<12000 && habitat.active()==2;++i) habitat.step(.05f);
    CHECK(habitat.active()==1 && habitat.chaos());
    CHECK(pair.serialize()==protectedSave); // simulation alone never changes storage
    CHECK(habitat.logSize()==0); // no headline before the loss is committed
    CHECK(habitat.pruneKilled(pair)==1);
    CHECK(habitat.logSize()==1);
    const auto& meal=habitat.latestMeal(0);
    CHECK(meal.predator.collectionId==1 && meal.prey.collectionId==2);
    CHECK(meal.predator.name.view()=="Pierumato" && meal.prey.name.view()=="Iivana Julma");
    CHECK(meal.prey.generation==prey.critter.generation);
    CHECK(habitat.eatenAncestor(prey.seed,birthRecord(prey.critter))!=nullptr);
    CHECK(habitat.eatenAncestor(prey.seed+1,birthRecord(prey.critter))==nullptr);
    CHECK(habitat.eatenAncestor(prey.seed,birthRecord(hunter.critter))==nullptr);
    const auto headline=TerrariumHabitat::headline(meal);
    CHECK(std::string_view(headline.data())=="Pierumato just digested Iivana Julma and it was obviously delicious.");
    CHECK(pair.size()==1 && pair.at(0).collectionId==1 && habitat.size()==1);
    CHECK(habitat.pruneKilled(pair)==0 && habitat.logSize()==1);
    habitat.toggleChaos();
    CHECK(habitat.active()==1 && !habitat.chaos());
    habitat.reset(pair);
    CHECK(habitat.logSize()==1 && habitat.latestMeal(0).prey.name.view()=="Iivana Julma");
    // More meals than the ring capacity: keep the latest events, even for unnamed specimens.
    for(std::size_t n=0;n<TerrariumHabitat::kLogCapacity+2;++n) {
        prey.seed=800+n;
        CHECK(pair.collect(prey).status==Add::Added);
        habitat.reset(pair); habitat.toggleChaos();
        for(int i=0;i<12000&&habitat.active()==2;++i) habitat.step(.05f);
        CHECK(habitat.pruneKilled(pair)==1);
    }
    CHECK(habitat.logSize()==TerrariumHabitat::kLogCapacity);
    CHECK(habitat.latestMeal(0).prey.name.empty());
    CHECK(habitat.latestMeal(0).sequence==TerrariumHabitat::kLogCapacity+2);
    CHECK(std::string_view(TerrariumHabitat::headline(habitat.latestMeal(0)).data()).find("Specimen #")!=std::string_view::npos);
    Terrarium survivor;
    CHECK(survivor.deserialize(pair.serialize()) && survivor.size()==1 && survivor.at(0).collectionId==1);
    for(int i=0;i<10;++i) habitat.addLight();
    CHECK(habitat.lights()==TerrariumHabitat::kMaxLights);
    const auto oldLight=habitat.light(habitat.lights()-1);
    habitat.cycleLight(); CHECK(habitat.light(habitat.lights()-1).r!=oldLight.r || habitat.light(habitat.lights()-1).g!=oldLight.g);
    for(int i=0;i<10;++i) habitat.removeLight();
    CHECK(habitat.lights()==0);
    CHECK(pair.setLighting(custom));
    habitat.reset(pair);
    CHECK(habitat.lighting()==custom && !habitat.chaos());
    habitat.removeLight(); habitat.cycleLight(); habitat.toggleFlares();
    const auto editedLights=habitat.lighting();
    CHECK(pair.setLighting(editedLights));
    habitat.reset(pair);
    CHECK(habitat.lighting()==editedLights && !habitat.chaos());

    // Every visible corner stays inside the world when zoomed, turned or panned.
    float minY=0,maxY=0;
    for(int z=0;z<=Terrain::kRows;++z) for(int x=0;x<=Terrain::kColumns;++x) {
        const auto h=world.terrain().corner(x,z);minY=std::min(minY,h*90);maxY=std::max(maxY,h*70);
    }
    for(float aspect:{.5f,1.f,1.7778f,2.4f,3.55f}) for(float yaw:{0.f,.5f,1.57f,3.14f,4.7f})
        for(float pitch:{.2f,.85f,1.45f}) for(float x:{-100.f,kWorldWidth+100}) for(float z:{-100.f,kWorldHeight+100}) {
            const auto o=constrainWorldOrbit({x,z,yaw,pitch,2600},aspect,world.terrain(),minY,maxY);
            const auto f=orbitFootprint(o,aspect,minY,maxY+16);
            CHECK(o.x+f.minX>=3.9f && o.x+f.maxX<=kWorldWidth-3.9f);
            CHECK(o.z+f.minZ>=3.9f && o.z+f.maxZ<=kWorldHeight-3.9f);
        }
    CHECK(loaded.deserialize("OTTIAISET_TERRARIUM 1\n0\n") && loaded.size() == 0);

    // Native persistence: first save, replacement, reload, and preservation of an
    // invalid/unsupported save. Never use the player's preference directory.
    const auto dir = std::filesystem::temp_directory_path() /
        ("ottiaiset-terrarium-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(std::filesystem::create_directory(dir));
    {
        TerrariumStorage storage;
        CHECK(storage.load(loaded, dir) == TerrariumStorage::State::Ready);
        CHECK(storage.save(collection));
        CHECK(collection.remove(0));
        CHECK(storage.save(collection));
        Terrarium restored;
        TerrariumStorage reader;
        CHECK(reader.load(restored, dir) == TerrariumStorage::State::Ready);
        CHECK(restored.serialize() == collection.serialize());
        const auto path = dir / "terrarium.txt";
        std::ofstream(path, std::ios::trunc) << "unsupported";
        CHECK(reader.load(restored, dir) == TerrariumStorage::State::Invalid);
        CHECK(!reader.save(collection));
        std::string unchanged;
        std::ifstream(path) >> unchanged;
        CHECK(unchanged == "unsupported");

        // A future-version save is never replaced by an older executable.
        std::ofstream(path, std::ios::trunc) << "OTTIAISET_TERRARIUM 99\n0\n";
        CHECK(reader.load(restored, dir) == TerrariumStorage::State::UnsupportedVersion);
        CHECK(!reader.save(collection));
        std::ifstream future(path);
        std::string signature; int version = 0;
        future >> signature >> version;
        CHECK(version == 99);
        future.close();

        // Migrate an old stable-path save, keeping an exact backup.
        std::ofstream(path, std::ios::trunc) << legacy;
        CHECK(reader.load(restored, dir) == TerrariumStorage::State::Ready);
        CHECK(restored.size() == 2 && restored.at(1).collectionId == 2);
        const auto readAll = [](const std::filesystem::path& file) {
            std::ifstream in(file, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), {});
        };
        CHECK(readAll(dir / "terrarium.txt.backup-v1") == legacy);
        CHECK(readAll(path) == restored.serialize());
        std::ofstream(path, std::ios::trunc)<<v2;
        CHECK(reader.load(restored,dir)==TerrariumStorage::State::Ready);
        CHECK(readAll(dir/"terrarium.txt.backup-v2")==v2);
        CHECK(restored.at(0).collectionId==11 && restored.at(0).name.empty());
        CHECK(readAll(path)==restored.serialize());
        std::ofstream(path,std::ios::trunc)<<v3;
        CHECK(reader.load(restored,dir)==TerrariumStorage::State::Ready);
        CHECK(readAll(dir/"terrarium.txt.backup-v3")==v3);
        CHECK(restored.at(0).name.view()=="Pierumato" && restored.at(0).collectionId==11);
        CHECK(readAll(path)==restored.serialize());
        std::ofstream(path,std::ios::trunc)<<v4;
        CHECK(reader.load(restored,dir)==TerrariumStorage::State::Ready);
        CHECK(readAll(dir/"terrarium.txt.backup-v4")==v4);
        CHECK(restored.at(0).name.view()=="Pierumato" && restored.at(0).ancestors[0].id==4);
        CHECK(restored.lighting()==TerrariumLighting{});
        CHECK(restored.setLighting(custom) && reader.save(restored));
        CHECK(reader.load(restored,dir)==TerrariumStorage::State::Ready);
        CHECK(restored.lighting()==custom && restored.at(0).collectionId==11);
        // A legacy filename is preserved when the new stable location is created.
        std::filesystem::remove(path);
        const auto legacyPath = dir / "terrarium-v1.txt";
        std::ofstream(legacyPath) << legacy;
        CHECK(reader.load(restored, dir) == TerrariumStorage::State::Ready);
        CHECK(readAll(path) == restored.serialize() && readAll(legacyPath) == legacy);
        CHECK(reader.save(restored));
        CHECK(readAll(legacyPath) == legacy);

        // If a migration cannot preserve its original, leave the old save
        // intact and disallow subsequent mutations from overwriting it.
        const auto backup = dir / "terrarium.txt.backup-v1";
        std::filesystem::remove(backup);
        CHECK(std::filesystem::create_directory(backup));
        std::ofstream(path, std::ios::trunc) << legacy;
        CHECK(reader.load(restored, dir) == TerrariumStorage::State::MigrationFailed);
        CHECK(restored.size() == 2);
        CHECK(!reader.save(collection));
        CHECK(readAll(path) == legacy);

    }
    std::filesystem::remove_all(dir);
    std::puts("Terrarium tests passed");
}
