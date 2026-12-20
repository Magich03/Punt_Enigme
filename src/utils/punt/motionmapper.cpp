// Retarget SMD animation in the target skeleton's bind pose.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace std;

static void Check(bool ok, const string &message)
{
    if (!ok) throw runtime_error(message);
}

static string Lower(string text)
{
    for (char &c : text) c = char(tolower((unsigned char)c));
    return text;
}

struct Vec
{
    double x = 0, y = 0, z = 0;
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(double k) const { return {x*k,y*k,z*k}; }
    Vec Scale(Vec b) const { return {x*b.x,y*b.y,z*b.z}; }
    double Dot(Vec b) const { return x*b.x+y*b.y+z*b.z; }
    Vec Cross(Vec b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; }
    double Length() const { return sqrt(Dot(*this)); }
    Vec Unit() const { double d = Length(); return d < 1e-10 ? Vec{} : *this*(1/d); }
    Vec Perpendicular() const { return Cross(abs(z)<0.8 ? Vec{0,0,1} : Vec{0,1,0}).Unit(); }
};

static istream &operator>>(istream &in, Vec &v) { return in >> v.x >> v.y >> v.z; }
static ostream &operator<<(ostream &out, Vec v) { return out << v.x << ' ' << v.y << ' ' << v.z; }

struct Rotation
{
    Vec v;
    double w = 1;
    Rotation Inverse() const { return {v*(-1),w}; }
    Rotation Unit() const
    {
        double n = 1/sqrt(w*w+v.Dot(v));
        return {v*n,w*n};
    }
    Rotation operator*(Rotation b) const
    {
        return {b.v*w+v*b.w+v.Cross(b.v),w*b.w-v.Dot(b.v)};
    }
    Vec Apply(Vec p) const { return p+v.Cross(p*w+v.Cross(p))*2; }
    static Rotation FromAngles(Vec a)
    {
        a = a*0.5;
        return Rotation{{0,0,sin(a.z)},cos(a.z)} * Rotation{{0,sin(a.y),0},cos(a.y)}
            * Rotation{{sin(a.x),0,0},cos(a.x)};
    }
    Vec Angles() const
    {
        Vec x = Apply({1,0,0}), y = Apply({0,1,0}), z = Apply({0,0,1});
        double xy = hypot(x.x,x.y);
        if (xy < 1e-8) return {0,atan2(-x.z,xy),atan2(-y.x,y.y)};
        return {atan2(y.z,z.z),atan2(-x.z,xy),atan2(x.y,x.x)};
    }
    static Rotation Between(Vec a, Vec b)
    {
        a = a.Unit();
        b = b.Unit();
        double w = 1+a.Dot(b);
        if (w < 1e-10) return {a.Perpendicular(),0};
        return Rotation{a.Cross(b),w}.Unit();
    }
};

struct Transform { Vec pos; Rotation rot; };
using Pose = vector<Transform>;
struct Bone { int id, parent; string name; };
struct Frame { int time; Pose pose; };

struct Model
{
    vector<Bone> bones;
    map<int,int> ids;
    map<string,int> names;
    vector<int> order;
    vector<Frame> frames;
    string mesh;

    int Find(const string &name) const
    {
        auto it = names.find(Lower(name));
        return it == names.end() ? -1 : it->second;
    }
    int Index(int id) const
    {
        auto it = ids.find(id);
        Check(it != ids.end(),"Unknown bone index " + to_string(id));
        return it->second;
    }
    void Sort()
    {
        vector<vector<int>> children(bones.size());
        for (int i = 0; i < int(bones.size()); ++i)
        {
            int &parent = bones[i].parent;
            if (parent == -1) order.push_back(i);
            else children[parent = Index(parent)].push_back(i);
        }
        for (size_t i = 0; i < order.size(); ++i)
        {
            auto &next = children[order[i]];
            order.insert(order.end(),next.begin(),next.end());
        }
        Check(order.size()==bones.size() && !order.empty(),"Missing bones or circular hierarchy");
    }
    Pose World(const Pose &local) const
    {
        Pose world = local;
        for (int i : order)
        {
            int p = bones[i].parent;
            if (p == -1) continue;
            world[i].pos = world[p].pos+world[p].rot.Apply(local[i].pos);
            world[i].rot = (world[p].rot*local[i].rot).Unit();
        }
        return world;
    }
    double ChainLength(int i) const
    {
        double length = 0;
        for (; i >= 0 && bones[i].parent >= 0; i = bones[i].parent)
            length += frames[0].pose[i].pos.Length();
        return length;
    }
};

static bool Done(istream &line)
{
    string rest;
    return line && (!(line >> rest) || rest[0]=='#' || rest.compare(0,2,"//")==0);
}

static Model ReadModel(fs::path file, bool target)
{
    if (file.extension().empty()) file += ".smd";
    ifstream in(file);
    Check(bool(in),"Cannot read " + file.string());
    Model model;
    enum { Version, Nodes, Bones, Skeleton, Frames, Mesh } section = Version;
    vector<bool> seen;
    int lineNo = 0;
    string text;
    while (getline(in,text))
    {
        ++lineNo;
        if (section == Mesh)
        {
            if (target) model.mesh += text + '\n';
            else break;
            continue;
        }
        if (lineNo==1 && text.compare(0,3,"\xef\xbb\xbf")==0) text.erase(0,3);
        istringstream line(text);
        string word;
        if (!(line >> word) || word[0]=='#' || word.compare(0,2,"//")==0) continue;
        string where = file.string()+":"+to_string(lineNo)+" invalid SMD data";
        if (section==Version)
        {
            int version;
            Check(word=="version" && (line>>version) && version==1,where);
            section = Nodes;
        }
        else if (section==Nodes)
        {
            Check(word=="nodes",where);
            section = Bones;
        }
        else if (section==Bones && word=="end")
        {
            model.Sort();
            section = Skeleton;
        }
        else if (section==Bones)
        {
            line.clear();
            line.seekg(0);
            Bone b;
            Check((line>>b.id>>quoted(b.name)>>b.parent) && Done(line) && b.id>=0 && !b.name.empty(),where);
            int index = int(model.bones.size());
            Check(model.ids.emplace(b.id,index).second && model.names.emplace(Lower(b.name),index).second,
                  where+" (duplicate bone)");
            model.bones.push_back(b);
        }
        else if (section==Skeleton)
        {
            Check(word=="skeleton",where);
            section = Frames;
        }
        else if (word=="time" || word=="end")
        {
            if (model.frames.size()==1)
                Check(find(seen.begin(),seen.end(),false)==seen.end(),where+" (incomplete reference pose)");
            if (word=="end") { section = Mesh; continue; }
            int time;
            Check((line>>time) && Done(line) && (model.frames.empty() || time>model.frames.back().time),where);
            Pose pose = model.frames.empty() ? Pose(model.bones.size()) : model.frames.back().pose;
            model.frames.push_back({time,move(pose)});
            seen.assign(model.bones.size(),false);
        }
        else
        {
            line.clear();
            line.seekg(0);
            int id;
            Vec pos,angles;
            Check(!model.frames.empty() && (line>>id>>pos>>angles) && Done(line),where);
            int i = model.Index(id);
            Check(!seen[i],where+" (duplicate transform)");
            seen[i] = true;
            model.frames.back().pose[i] = {pos,Rotation::FromAngles(angles)};
        }
    }
    Check(section==Mesh && !model.frames.empty() && !in.bad(),"Incomplete SMD: "+file.string());
    return model;
}

static const char defaults[] = R"(# Root travel follows the length of the reference chain.
rootScaleJoint ValveBiped.Bip01_L_Foot
rootScaleAmount 1.0
toeFloorZ 2.7777
twoJointIKSolve ValveBiped.Bip01_L_Foot
reverseSolve 0
extremityScale 1.0
limbRootOffsetScale 1 1 0
twoJointIKSolve ValveBiped.Bip01_R_Foot
reverseSolve 0
extremityScale 1.0
limbRootOffsetScale 1 1 0
oneJointPlaneConstraint ValveBiped.Bip01_L_Toe0
oneJointPlaneConstraint ValveBiped.Bip01_R_Toe0
twoJointIKSolve ValveBiped.Bip01_R_Hand
reverseSolve 1
extremityScale 1.0
limbRootOffsetScale 0 0 1
twoJointIKSolve ValveBiped.Bip01_L_Hand
reverseSolve 1
extremityScale 1.0
limbRootOffsetScale 0 0 1
)";

struct Constraint
{
    string name;
    bool plane, reverse = false;
    double scale = 1;
    Vec offset;
};

struct Settings
{
    string rootJoint;
    double rootAmount = 1, scale = 1, floor = 0;
    map<string,double> joints;
    vector<Constraint> constraints;

    void Parse(istream &input)
    {
        string text;
        int n = 0;
        while (getline(input,text))
        {
            ++n;
            istringstream line(text);
            string cmd,name;
            if (!(line>>cmd) || cmd[0]=='#' || cmd.compare(0,2,"//")==0) continue;
            cmd = Lower(cmd);
            string error = "Invalid template line "+to_string(n)+": "+text;
            if (cmd=="rootscalejoint") line>>quoted(rootJoint);
            else if (cmd=="rootscaleamount") line>>rootAmount;
            else if (cmd=="toefloorz") line>>floor;
            else if (cmd=="skeletonscale") line>>scale;
            else if (cmd=="jointscale")
            {
                line>>quoted(name);
                line>>joints[Lower(name)];
            }
            else if (cmd=="twojointiksolve" || cmd=="onejointplaneconstraint")
            {
                line>>quoted(name);
                constraints.push_back({name,cmd=="onejointplaneconstraint"});
            }
            else
            {
                Check(!constraints.empty() && !constraints.back().plane,error);
                auto &ik = constraints.back();
                if (cmd=="reversesolve") line>>ik.reverse;
                else if (cmd=="extremityscale") line>>ik.scale;
                else if (cmd=="limbrootoffsetscale") line>>ik.offset;
                else throw runtime_error(error);
            }
            Check(Done(line),error);
        }
        Check(!input.bad(),"Error reading template");
    }
};

static void SetWorldRotation(const Model &model, Pose &pose, Pose &world, int i, Rotation rot)
{
    int parent = model.bones[i].parent;
    pose[i].rot = (parent<0 ? rot : world[parent].rot.Inverse()*rot).Unit();
    world = model.World(pose);
}

static void FloorConstraint(const Model &model, Pose &pose, Pose &world, int end, double floor)
{
    int parent = model.bones[end].parent;
    if (parent<0 || world[end].pos.z >= floor) return;
    Vec origin = world[parent].pos, v = world[end].pos-origin;
    double length = v.Length();
    if (length < 1e-8) return;
    double height = clamp(floor-origin.z,-length,length);
    Vec horizontal = Vec{v.x,v.y,0}.Unit();
    if (horizontal.Length()==0) horizontal = {1,0,0};
    Vec goal = horizontal*sqrt(max(0.0,length*length-height*height))+Vec{0,0,height};
    SetWorldRotation(model,pose,world,parent,Rotation::Between(v,goal)*world[parent].rot);
}

static void TwoJointIK(const Model &model, Pose &pose, Pose &world, int end, Vec goal, bool reverse)
{
    int mid = model.bones[end].parent;
    if (mid<0 || model.bones[mid].parent<0) return;
    int start = model.bones[mid].parent;
    Vec a = world[start].pos, b = world[mid].pos, c = world[end].pos;
    double upper = (b-a).Length(), lower = (c-b).Length();
    if (upper < 1e-8 || lower < 1e-8 || (goal-c).Length()<1e-7) return;
    Rotation endRotation = world[end].rot;
    Vec axis = (goal-a).Unit();
    if (axis.Length()==0) axis = (b-a).Unit();
    double distance = clamp((goal-a).Length(),max(1e-9,abs(upper-lower)),upper+lower);
    double along = (upper*upper-lower*lower+distance*distance)/(2*distance);
    double height = sqrt(max(0.0,upper*upper-along*along));
    Vec bend = (b-a)-axis*(b-a).Dot(axis);
    if (bend.Length()<1e-7) bend = axis.Perpendicular()*(reverse ? -1 : 1);
    Vec elbow = axis*along+bend.Unit()*height;
    SetWorldRotation(model,pose,world,start,Rotation::Between(b-a,elbow)*world[start].rot);
    Vec forearm = world[end].pos-world[mid].pos;
    SetWorldRotation(model,pose,world,mid,Rotation::Between(forearm,axis*distance-elbow)*world[mid].rot);
    SetWorldRotation(model,pose,world,end,endRotation);
}

struct Mapper
{
    const Model &source, &target;
    const Settings &settings;
    vector<int> match;
    vector<double> scales;
    Pose sourceBind, targetBind;
    double rootScale;

    Mapper(const Model &src, const Model &dst, const Settings &options, bool verbose)
        : source(src), target(dst), settings(options)
    {
        sourceBind = source.World(source.frames[0].pose);
        targetBind = target.World(target.frames[0].pose);
        rootScale = settings.rootAmount*settings.scale;
        double from = source.ChainLength(source.Find(settings.rootJoint));
        double to = target.ChainLength(target.Find(settings.rootJoint));
        if (from>1e-8 && to>1e-8) rootScale *= to/from;
        int mapped = 0;
        for (const Bone &bone : target.bones)
        {
            int i = source.Find(bone.name);
            match.push_back(i);
            auto scale = settings.joints.find(Lower(bone.name));
            double factor = bone.parent<0 ? rootScale : settings.scale;
            scales.push_back(scale==settings.joints.end() ? factor : factor*scale->second);
            if (i>=0) ++mapped;
            else if (verbose) cerr<<"Keeping reference transform for "<<bone.name<<'\n';
        }
        Check(mapped>0,"No matching bone names");
        if (verbose) cerr<<"Mapped "<<mapped<<" target bones, root scale "<<rootScale<<'\n';
    }

    Pose Retarget(const Frame &frame) const
    {
        Pose pose = target.frames[0].pose;
        if (&frame==&source.frames[0]) return pose;
        const Pose &bind = source.frames[0].pose;
        for (int i : target.order)
        {
            int j = match[i];
            if (j<0) continue;
            const Transform &anim = frame.pose[j];
            pose[i].pos = pose[i].pos+(anim.pos-bind[j].pos)*scales[i];
            pose[i].rot = (pose[i].rot*bind[j].rot.Inverse()*anim.rot).Unit();
        }
        Pose animated = source.World(frame.pose), world = target.World(pose);
        for (const Constraint &rule : settings.constraints)
        {
            int end = target.Find(rule.name);
            if (end<0 || match[end]<0) continue;
            if (rule.plane)
            {
                FloorConstraint(target,pose,world,end,settings.floor);
                continue;
            }
            int mid = target.bones[end].parent;
            int start = mid<0 ? -1 : target.bones[mid].parent;
            if (start<0 || match[start]<0) continue;
            int s = match[start], e = match[end];
            // Separate limb motion from root travel so planted feet can follow a scaled stride.
            Vec sourceTravel = animated[s].pos-sourceBind[s].pos;
            Vec targetTravel = world[start].pos-targetBind[start].pos;
            Vec limbDelta = animated[e].pos-sourceBind[e].pos-sourceTravel;
            Vec goal = targetBind[end].pos+targetTravel+limbDelta*(settings.scale*rule.scale)
                +(sourceTravel*rootScale-targetTravel).Scale(rule.offset);
            TwoJointIK(target,pose,world,end,goal,rule.reverse);
        }
        return pose;
    }

    void Write(ostream &out) const
    {
        out<<"version 1\nnodes\n";
        for (const Bone &bone : target.bones)
            out<<bone.id<<' '<<quoted(bone.name)<<' '<<(bone.parent<0 ? -1 : target.bones[bone.parent].id)<<'\n';
        out<<"end\nskeleton\n"<<fixed<<setprecision(9);
        for (const Frame &frame : source.frames)
        {
            Pose pose = Retarget(frame);
            out<<"time "<<frame.time<<'\n';
            for (size_t i = 0; i < pose.size(); ++i)
            {
                Vec pos = pose[i].pos, angles = pose[i].rot.Angles();
                Check(isfinite(pos.Length()) && isfinite(angles.Length()),"Invalid transform in "+target.bones[i].name);
                out<<target.bones[i].id<<' '<<pos<<' '<<angles<<'\n';
            }
        }
        out<<"end\n"<<target.mesh;
    }
};

static void Run(int argc, char **argv)
{
    const char *usage = "motionmapper [-quiet] [-verbose] [-templateFile file] source.smd target.smd output.smd\n"
                        "motionmapper -printTemplate";
    bool quiet = false, verbose = false;
    vector<fs::path> paths;
    fs::path config;
    for (int i = 1; i < argc; ++i)
    {
        string option = Lower(argv[i]);
        if (option=="-printtemplate" || option=="-printtemplates") { cout<<defaults; return; }
        if (option=="-quiet") quiet = true;
        else if (option=="-verbose") verbose = true;
        else if (option=="-templatefile")
        {
            Check(++i<argc,"-templateFile requires a path");
            config = argv[i];
        }
        else if (option.empty() || option[0]=='-') throw runtime_error(usage);
        else paths.emplace_back(argv[i]);
    }
    Check(paths.size()==3,usage);
    Settings settings;
    if (config.empty())
    {
        istringstream input(defaults);
        settings.Parse(input);
    }
    else
    {
        ifstream input(config);
        Check(bool(input),"Cannot read "+config.string());
        settings.Parse(input);
    }
    for (auto &path : paths) if (path.extension().empty()) path += ".smd";
    auto source = ReadModel(paths[0],false), target = ReadModel(paths[1],true);
    Mapper mapper(source,target,settings,verbose && !quiet);
    if (fs::exists(paths[2]))
        for (int i : {0,1}) Check(!fs::equivalent(paths[i],paths[2]),"Output would overwrite an input");
    ostringstream result;
    mapper.Write(result);
    ofstream output(paths[2]);
    output<<result.str();
    output.close();
    Check(bool(output),"Cannot write "+paths[2].string());
    if (!quiet) cout<<"Mapped "<<source.frames.size()<<" frames onto "<<target.bones.size()<<" bones\n";
}

int main(int argc, char **argv)
{
    try { Run(argc,argv); return 0; }
    catch (const exception &e) { cerr<<e.what()<<'\n'; return 1; }
}
