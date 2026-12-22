
#include <math.h>
#include <string.h>

#include <algorithm>
#include <cstddef>
#include <limits>

#include "H_Graphics.h"
#include "H_Object.h"
#include "H_Standard.h"

bool OFFObject::UseOptimizedDraw = false;

const Color OFFObject::Polygon::DefaultColor = Grey;

template<> list<HPointer<Texture>::Ref > HPointer<Texture>::RefList;

//CLASS OFFObject::Point:
OFFObject::Vertex::Vertex()
{}
OFFObject::Vertex::Vertex(const Point3D &APosition, const Point3D &ANormal, const Point2D &ATexCoord) :
		Position(APosition),
		Normal(ANormal),
		TexCoord(ATexCoord)
{}
OFFObject::Vertex::Vertex(const OFFObject::Vertex &AVertex) :
		Position(AVertex.Position),
		Normal(AVertex.Normal),
		TexCoord(AVertex.TexCoord)
{}
istream &OFFObject::Vertex::Read(istream &in)
{
	//do not read normal: it is calculated automatically
	in >> Position;
	in >> TexCoord;
	return in;
}
ostream &OFFObject::Vertex::Write(ostream &out) const
{
	out << Position;
	out << TexCoord;
	return out;
}
istream &operator >> (istream &in, OFFObject::Vertex &AVertex)
{
	return AVertex.Read(in);
}
ostream &operator << (ostream &out, const OFFObject::Vertex &AVertex)
{
	return AVertex.Write(out);
}

//CLASS OFFObject::Polygon:
OFFObject::Polygon::Polygon() {}

OFFObject::Polygon::~Polygon() {}

void OFFObject::Polygon::InitNormal(const vector<OFFObject::Vertex>& OFFVertexes)
{
	Normal = (OFFVertexes[IndexVertexes[2]].Position-OFFVertexes[IndexVertexes[0]].Position)
		^(OFFVertexes[IndexVertexes[1]].Position-OFFVertexes[IndexVertexes[0]].Position);
	Normal.normalize();
}

void OFFObject::Polygon::Invert()
{
	unsigned int swap;
	for (unsigned int k=0 ; k<IndexVertexes.size()/2 ; k++)
	{
		swap = IndexVertexes[k];
		IndexVertexes[k] = IndexVertexes[IndexVertexes.size()-k-1];
		IndexVertexes[IndexVertexes.size()-k-1] = swap;
	}
}

istream &OFFObject::Polygon::Read(istream &in)
{
	unsigned int size;
	in >> size;
	IndexVertexes.resize(size);
	for (unsigned int i=0 ; i<IndexVertexes.size() ; i++)
		in >> IndexVertexes[i];

	//if there is color data, read it
	EatWhite(in);
	if (in.peek() == '0' || in.peek() == '1') // there is a color
		in >> MyColor;
	else //no color found in file
		MyColor = DefaultColor;
	return in;
}
ostream &OFFObject::Polygon::Write(ostream &out) const
{
	out << (IndexVertexes.size());
	for (unsigned int i=0 ; i<IndexVertexes.size() ; i++)
		out << " " << IndexVertexes[i];
	out << "\t" << MyColor;
	return out;
}
istream &operator >> (istream &in, OFFObject::Polygon &APolygon)
{
	return APolygon.Read(in);
}
ostream &operator << (ostream &out, OFFObject::Polygon &APolygon)
{
	return APolygon.Write(out);
}

//CLASS OFFObject::Buffer:
void OFFObject::Buffer::AddVertex(const OFFObject::Vertex &AOFFVertex)
{
	Vertexes.push_back(AOFFVertex);
}

void OFFObject::Buffer::AddPolygon(const OFFObject::Polygon &ATriangle)
{
	Polygons.push_back(ATriangle);
}

void OFFObject::Buffer::SetTexture(const char *ATextureName)
{
	TextureName = ATextureName;
}

void OFFObject::Buffer::ReturnOffObject(OFFObject &tmp)
{
	tmp.MyTexture = TextureName.empty() ? nullptr : make_shared<Texture>(TextureName.c_str());
	tmp.Allocate(Vertexes.size(), Polygons.size());

	copy(Vertexes.begin(), Vertexes.end(), tmp.MyOFFVertexes.begin());
	copy(Polygons.begin(), Polygons.end(), tmp.MyOFFPolygons.begin());

	tmp.InitMyData();
}

//CLASS OFFObject:
OFFObject::OFFObject() :
	IsSmooth(true)
{}

OFFObject::~OFFObject()
{
	Release();
}

void OFFObject::Allocate(size_t NbVertexs, size_t NbPolygons)
{
	MyOFFPolygons.resize(NbPolygons);
	MyOFFVertexes.resize(NbVertexs);
}

void OFFObject::Release()
{
	MyTexture.reset();
	MyBuffers.reset();
}


bool OFFObject::IsInit()
{
	return MyOFFVertexes.size() != 0;
}

void OFFObject::readfile(const char* FileName)
{
	try
	{
		Release();
		//cout << "    " << FileName << "\n";
		ifstream infile;
		OpenDataFile(infile, FileName);

		bool IsTextured = false;
		IsSmooth = true;
		if (infile.peek() == 'o' || infile.peek() == 'O')
		{
			string TrashText;
			ReadTextLine(infile, TrashText);
			IsTextured = (TrashText == "OFF2");
		}
		if (IsTextured)
		{
			string TextureName;
			ReadTextLine(infile, TextureName);
			string TextureFile = PathOf(FileName)+'/'+TextureName;
			MyTexture = make_shared<Texture>(TextureFile.c_str());
		}
		unsigned int NVERTICES, NFACES, NEDGES;
		infile >> NVERTICES >> NFACES >> NEDGES;
		Allocate(NVERTICES, NFACES);
		//cout << read all the points from the file
		for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
		{
			infile >> MyOFFVertexes[i].Position;
			if (IsTextured)
				infile >> MyOFFVertexes[i].TexCoord;
		}

		//cout << read all the faces from the file
		for (unsigned int j=0 ; j<MyOFFPolygons.size() ; j++)
			infile >> MyOFFPolygons[j];

		//cout << "initializing OFF data...\n";
		InitMyData();
	}
	catch (const HException &E)
	{
		Release();
		throw HException(string("problem with OFF object \"")+TitleOf(FileName)+"\":\n"+E.what());
	}
}

void OFFObject::writefile(const char* FileName)
{
	ofstream outfile(FileName, ios::out);
	if (MyTexture != 0)
		outfile << "OFF2\n" << (*MyTexture).Title() << "\n";
	else
		outfile << "OFF\n";
	outfile << MyOFFVertexes.size() << " ";
	outfile << MyOFFPolygons.size() << " 0\n";
	//0 is the number of edges, for compatibility with OFF format
	for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
	{
		outfile << MyOFFVertexes[i].Position;
		if (MyTexture != 0)
			outfile << "\t" << MyOFFVertexes[i].TexCoord;
		outfile << endl;
	}
	
	outfile << endl;

	//write all the faces from the file
	for (unsigned int j=0 ; j<MyOFFPolygons.size() ; j++)
		outfile << MyOFFPolygons[j] << endl;
}


void OFFObject::debug_dump()
{
	ofstream outfile("dump.txt", ios::out);
	if (MyTexture != 0)
		outfile << "OFF2\n" << (*MyTexture).Title() << "\n";
	else
		outfile << "OFF\n";
	outfile << MyOFFVertexes.size() << " ";
	outfile << MyOFFPolygons.size() << " 0\n";
	//0 is the number of edges, for compatibility with OFF format
	for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
	{
		outfile << "pos:" << MyOFFVertexes[i].Position;
		if (MyTexture != 0)
			outfile << "\ttex:" << MyOFFVertexes[i].TexCoord;
		outfile << "normal:" << MyOFFVertexes[i].Normal;
		outfile << endl;
	}
	
	outfile << endl;

	//write all the faces from the file
	for (unsigned int j=0 ; j<MyOFFPolygons.size() ; j++)
		outfile << MyOFFPolygons[j] << endl;
}

void OFFObject::InitMyData()
{
	unsigned int i,j;

	MyBuffers.reset();

	//init the polygon normals
	for (i=0 ; i<MyOFFPolygons.size() ; i++)
		MyOFFPolygons[i].InitNormal(MyOFFVertexes);

	//initialize the vertex normals
	for (i=0 ; i<MyOFFVertexes.size() ; i++)
		MyOFFVertexes[i].Normal = Point3D(0,0,0);
	
	for (i=0 ; i<MyOFFPolygons.size() ; i++)
		for (j=0 ; j<MyOFFPolygons[i].IndexVertexes.size() ; j++)
			MyOFFVertexes[MyOFFPolygons[i].IndexVertexes[j]].Normal += MyOFFPolygons[i].Normal;

	for (i=0 ; i<MyOFFVertexes.size() ; i++)
		MyOFFVertexes[i].Normal.normalize();
}

void OFFObject::Center()
{
	unsigned int i;
	//calculate the barycenter
	Point3D BaryC(0,0,0);
	for (i=0 ; i<MyOFFVertexes.size() ; i++)
		BaryC += MyOFFVertexes[i].Position;
	BaryC /= (REAL)MyOFFVertexes.size();

	//move the object to the origine
	for (i=0 ; i<MyOFFVertexes.size() ; i++)
		MyOFFVertexes[i].Position -= BaryC;
		
	InitMyData();
}
void OFFObject::Scale(const Point3D &scale)
{
	for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
	{
		MyOFFVertexes[i].Position.x() = MyOFFVertexes[i].Position.x()*scale.x();
		MyOFFVertexes[i].Position.y() = MyOFFVertexes[i].Position.y()*scale.y();
		MyOFFVertexes[i].Position.z() = MyOFFVertexes[i].Position.z()*scale.z();
	}
	InitMyData();
}

void OFFObject::draw(const Ref &Position)
{
	//is the object initialized?
	if (!IsInit()) return;

	//do we have to use the texture?
	if
	(
		(! Hgl::IsEnabled(Hgl::SHADOW))
		&& (MyTexture != 0)
		&& (Hgl::GetTextureMode() != Hgl::NONE)
	)
		MyTexture->Use();
	else
		glDisable(GL_TEXTURE_2D);

	//draw at the correct location
	glPushMatrix();
	Hgl::Relocate(Position);
	if (UseOptimizedDraw)
		GLdraw(!Hgl::IsEnabled(Hgl::SHADOW));
	else
		GLdraw_NoOpt(!Hgl::IsEnabled(Hgl::SHADOW));
	glPopMatrix();
}

namespace
{
	struct MeshVertex
	{
		Point3D position, normal;
		Point2D uv;
		Color color;
	};
}

// Copies can share the immutable upload until InitMyData invalidates it.
struct OFFObject::MeshBuffers
{
	GLuint VertexBuffer = 0;
	GLuint IndexBuffer = 0;
	GLsizei IndexCount = 0;

	~MeshBuffers()
	{
		if (VertexBuffer || IndexBuffer)
		{
			const GLuint names[] = {VertexBuffer, IndexBuffer};
			Hgl::DeleteBuffers(2, names);
		}
	}

	void Bind() const
	{
		Hgl::BindBuffer(GL_ARRAY_BUFFER, VertexBuffer);
		Hgl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, IndexBuffer);
	}

	bool Upload(const vector<MeshVertex> &vertices, const vector<GLuint> &indices)
	{
		if (indices.empty() || indices.size() > std::numeric_limits<GLsizei>::max())
			return false;

		Hgl::PurgeError();
		GLuint names[2] = {};
		Hgl::GenBuffers(2, names);
		if (names[0] && names[1])
		{
			Hgl::BindBuffer(GL_ARRAY_BUFFER, names[0]);
			Hgl::BufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(MeshVertex),
				vertices.data(), GL_STATIC_DRAW);
			Hgl::BindBuffer(GL_ELEMENT_ARRAY_BUFFER, names[1]);
			Hgl::BufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint),
				indices.data(), GL_STATIC_DRAW);
		}
		if (glGetError() != GL_NO_ERROR || !names[0] || !names[1])
		{
			Hgl::DeleteBuffers(2, names);
			cout << "Mesh upload failed, using immediate mode.\n";
			return false;
		}
		VertexBuffer = names[0];
		IndexBuffer = names[1];
		IndexCount = static_cast<GLsizei>(indices.size());
		return true;
	}
};

bool OFFObject::BuildBuffers()
{
	vector<MeshVertex> vertices;
	vector<GLuint> indices;
	vertices.reserve(MyOFFVertexes.size());
	indices.reserve(3 * MyOFFPolygons.size());

	// Reuse source vertices unless a face changes their normal or color.
	constexpr GLuint unused = std::numeric_limits<GLuint>::max();
	vector<GLuint> last(MyOFFVertexes.size(), unused);
	for (const Polygon &face : MyOFFPolygons)
	{
		if (face.IndexVertexes.size() < 3) continue;
		const Color &color = MyTexture ? White : face.MyColor;
		GLuint first = 0, previous = 0;
		for (size_t i = 0; i < face.IndexVertexes.size(); ++i)
		{
			const GLuint source = face.IndexVertexes[i];
			const Vertex &v = MyOFFVertexes[source];
			const Point3D &normal = IsSmooth ? v.Normal : face.Normal;
			GLuint &current = last[source];
			if (current == unused || vertices[current].normal != normal || vertices[current].color != color)
			{
				current = static_cast<GLuint>(vertices.size());
				vertices.push_back({v.Position, normal, MyTexture ? v.TexCoord : Point2D(0,0), color});
			}
			if (i == 0) first = current;
			if (i >= 2)
			{
				indices.push_back(first);
				indices.push_back(previous);
				indices.push_back(current);
			}
			previous = current;
		}
	}

	// An empty cache records a failed upload until the mesh changes.
	MyBuffers = make_shared<MeshBuffers>();
	return MyBuffers->Upload(vertices, indices);
}

void OFFObject::GLdraw(bool UseMaterial)
{
	if (!Hgl::HasBufferObjects() || (MyBuffers && !MyBuffers->IndexCount))
		return GLdraw_NoOpt(UseMaterial);

	glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
	if (MyBuffers)
		MyBuffers->Bind();
	else if (!BuildBuffers())
	{
		glPopClientAttrib();
		return GLdraw_NoOpt(UseMaterial);
	}

	glPushAttrib(GL_CURRENT_BIT);
	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(3, GL_FLOAT, sizeof(MeshVertex), nullptr);
	glDisableClientState(GL_NORMAL_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	// Shadows use the caller's color and only need positions.
	if (UseMaterial)
	{
		glEnableClientState(GL_NORMAL_ARRAY);
		glNormalPointer(GL_FLOAT, sizeof(MeshVertex), reinterpret_cast<const void *>(offsetof(MeshVertex, normal)));
		if (MyTexture)
		{
			glEnableClientState(GL_TEXTURE_COORD_ARRAY);
			glTexCoordPointer(2, GL_FLOAT, sizeof(MeshVertex), reinterpret_cast<const void *>(offsetof(MeshVertex, uv)));
		}
		else
		{
			glEnableClientState(GL_COLOR_ARRAY);
			glColorPointer(3, GL_FLOAT, sizeof(MeshVertex), reinterpret_cast<const void *>(offsetof(MeshVertex, color)));
		}
	}
	glDrawElements(GL_TRIANGLES, MyBuffers->IndexCount, GL_UNSIGNED_INT, nullptr);
	glPopAttrib();
	glPopClientAttrib();
}

void OFFObject::GLdraw_NoOpt(bool UseMaterial)
{
	if (UseMaterial)
	{
		for (vector<Polygon>::iterator I=MyOFFPolygons.begin() ; I!=MyOFFPolygons.end() ; I++)
		{
			if (!IsSmooth)
				Hgl::Normal(I->Normal);
			if (MyTexture == 0)
				Hgl::SetColor(I->MyColor);
			Hgl::Begin(GL_POLYGON);
			for (unsigned int i=0 ; i<I->IndexVertexes.size() ; i++)
			{
				if (IsSmooth)
					Hgl::Normal(MyOFFVertexes[I->IndexVertexes[i]].Normal);
				if (MyTexture != 0)
					Hgl::TexCoord(MyOFFVertexes[I->IndexVertexes[i]].TexCoord);
				Hgl::Vertex(MyOFFVertexes[I->IndexVertexes[i]].Position);
			}
			Hgl::End();
		}
	}
	else
	{
		for (vector<Polygon>::iterator I=MyOFFPolygons.begin() ; I!=MyOFFPolygons.end() ; I++)
		{
			Hgl::Begin(GL_POLYGON);
			for (unsigned int i=0 ; i<I->IndexVertexes.size() ; i++)
				Hgl::Vertex(MyOFFVertexes[I->IndexVertexes[i]].Position);
			Hgl::End();
		}
	}
}

REAL OFFObject::GetMaxDist()
{
	REAL MaxDist = 0;
	for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
		MaxDist = max(MaxDist,MyOFFVertexes[i].Position.norm());
	return MaxDist;
}
void OFFObject::InvertNormals()
{
	for (unsigned int i=0 ; i<MyOFFPolygons.size() ; i++)
		MyOFFPolygons[i].Invert();
	InitMyData();
}

void OFFObject::Rotate(const Point3D &K)
{
	for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
		RotateAround(MyOFFVertexes[i].Position,K);
	InitMyData();
}
void OFFObject::Translate(const Point3D &K)
{
	for (unsigned int i=0 ; i<MyOFFVertexes.size() ; i++)
		MyOFFVertexes[i].Position += K;
	InitMyData();
}

void OFFObject::SetShading(bool AIsSmooth)
{
	IsSmooth = AIsSmooth;
	InitMyData();
}

bool OFFObject::GetShading()
{
	return IsSmooth;
}
