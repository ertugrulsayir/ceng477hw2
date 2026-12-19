#include <iostream>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <set>
#include <map>

#include "JsonParser.h"
#include "Triangle.h"
#include "Helpers.h"
#include "Scene.h"
#include "Vec4WithColor.h"
#include "Vec4.h"

using namespace std;

/*
	Parses JSON file
*/
Scene::Scene(const char *jsonPath)
{
	JsonValue root = JsonParser::parseFile(jsonPath);

	// read background color
	const JsonValue &bg = root["backgroundColor"];
	backgroundColor.r = bg[0].asDouble();
	backgroundColor.g = bg[1].asDouble();
	backgroundColor.b = bg[2].asDouble();

	// read culling
	this->cullingEnabled = root["culling_enabled"].asBool();

	// read cameras
	const auto &camArr = root["cameras"].asArray();
	for (size_t i = 0; i < camArr.size(); i++)
	{
		const JsonValue &camObj = camArr[i];
		Camera *camera = new Camera();

		camera->cameraId = camObj["id"].asInt();

		// read projection type
		const string &projType = camObj["type"].asString();
		if (projType == "orthographic")
		{
			camera->projectionType = ORTOGRAPHIC_PROJECTION;
		}
		else
		{
			camera->projectionType = PERSPECTIVE_PROJECTION;
		}

		const JsonValue &pos = camObj["position"];
		camera->position.x = pos[0].asDouble();
		camera->position.y = pos[1].asDouble();
		camera->position.z = pos[2].asDouble();

		const JsonValue &gaze = camObj["gaze"];
		camera->gaze.x = gaze[0].asDouble();
		camera->gaze.y = gaze[1].asDouble();
		camera->gaze.z = gaze[2].asDouble();

		const JsonValue &up = camObj["up"];
		camera->v.x = up[0].asDouble();
		camera->v.y = up[1].asDouble();
		camera->v.z = up[2].asDouble();

		// Normalize gaze direction
		camera->gaze = normalizeVec3(camera->gaze);

		// w = -gaze (camera looks down -z)
		camera->w = inverseVec3(camera->gaze);

		// u = up × w    (right vector)
		camera->u = crossProductVec3(camera->v, camera->w);
		camera->u = normalizeVec3(camera->u);

		// v = w × u    (true up vector)
		camera->v = crossProductVec3(camera->w, camera->u);
		camera->v = normalizeVec3(camera->v);

		const JsonValue &plane = camObj["imagePlane"];
		camera->left = plane["left"].asDouble();
		camera->right = plane["right"].asDouble();
		camera->bottom = plane["bottom"].asDouble();
		camera->top = plane["top"].asDouble();
		camera->near = plane["near"].asDouble();
		camera->far = plane["far"].asDouble();
		camera->horRes = plane["horRes"].asInt();
		camera->verRes = plane["verRes"].asInt();

		camera->outputFilename = camObj["outputName"].asString();

		this->cameras.push_back(camera);
	}

	// read vertices
	const auto &vertArr = root["vertices"].asArray();
	this->vertices.reserve(vertArr.size());
	for (size_t i = 0; i < vertArr.size(); i++)
	{
		const JsonValue &vObj = vertArr[i];
		Vec3WithColor *vertex = new Vec3WithColor();
		vertex->vertexId = vObj["id"].asInt();

		const JsonValue &pos = vObj["position"];
		vertex->x = pos[0].asDouble();
		vertex->y = pos[1].asDouble();
		vertex->z = pos[2].asDouble();

		const JsonValue &col = vObj["color"];
		vertex->color.r = col[0].asDouble();
		vertex->color.g = col[1].asDouble();
		vertex->color.b = col[2].asDouble();

		this->vertices.push_back(vertex);
	}

	// read translations
	const auto &trArr = root["translations"].asArray();
	for (size_t i = 0; i < trArr.size(); i++)
	{
		const JsonValue &tObj = trArr[i];
		Translation *translation = new Translation();

		translation->translationId = tObj["id"].asInt();
		const JsonValue &val = tObj["value"];
		translation->tx = val[0].asDouble();
		translation->ty = val[1].asDouble();
		translation->tz = val[2].asDouble();

		this->translations.push_back(translation);
	}

	// read scalings
	const auto &scArr = root["scalings"].asArray();
	for (size_t i = 0; i < scArr.size(); i++)
	{
		const JsonValue &sObj = scArr[i];
		Scaling *scaling = new Scaling();

		scaling->scalingId = sObj["id"].asInt();
		const JsonValue &val = sObj["value"];
		scaling->sx = val[0].asDouble();
		scaling->sy = val[1].asDouble();
		scaling->sz = val[2].asDouble();

		this->scalings.push_back(scaling);
	}

	// read rotations
	const auto &rotArr = root["rotations"].asArray();
	for (size_t i = 0; i < rotArr.size(); i++)
	{
		const JsonValue &rObj = rotArr[i];
		Rotation *rotation = new Rotation();

		rotation->rotationId = rObj["id"].asInt();
		rotation->angle = rObj["angle"].asDouble();
		const JsonValue &axis = rObj["axis"];
		rotation->ux = axis[0].asDouble();
		rotation->uy = axis[1].asDouble();
		rotation->uz = axis[2].asDouble();

		this->rotations.push_back(rotation);
	}

	// read meshes
	const auto &meshArr = root["meshes"].asArray();
	for (size_t i = 0; i < meshArr.size(); i++)
	{
		const JsonValue &mObj = meshArr[i];
		Mesh *mesh = new Mesh();

		mesh->meshId = mObj["id"].asInt();

		const auto &triArr = mObj["triangles"].asArray();
		mesh->triangles.reserve(triArr.size());
		for (size_t j = 0; j < triArr.size(); j++)
		{
			const JsonValue &tri = triArr[j];
			int vertexId1 = tri[0].asInt();
			int vertexId2 = tri[1].asInt();
			int vertexId3 = tri[2].asInt();

			Vec3WithColor v1 = *(this->vertices[vertexId1 - 1]);
			Vec3WithColor v2 = *(this->vertices[vertexId2 - 1]);
			Vec3WithColor v3 = *(this->vertices[vertexId3 - 1]);

			mesh->triangles.push_back(Triangle(v1, v2, v3));
		}

		mesh->numberOfTriangles = mesh->triangles.size();
		this->meshes.push_back(mesh);
	}

	// read instances
	const auto &instArr = root["instances"].asArray();
	for (size_t i = 0; i < instArr.size(); i++)
	{
		const JsonValue &instObj = instArr[i];
		Instance *instance = new Instance();

		instance->instanceId = instObj["id"].asInt();
		int meshId = instObj["meshId"].asInt();
		instance->mesh = *(this->meshes[meshId - 1]);

		const string &instType = instObj["type"].asString();
		if (instType == "wireframe")
		{
			instance->instanceType = WIREFRAME_INSTANCE;
		}
		else
		{
			instance->instanceType = SOLID_INSTANCE;
		}

		const auto &transArr = instObj["transformations"].asArray();
		for (size_t j = 0; j < transArr.size(); j++)
		{
			const JsonValue &tObj = transArr[j];
			const string &tType = tObj["type"].asString();
			int transformationId = tObj["id"].asInt();

			char transformationType = 't';
			if (tType == "translation")
				transformationType = 't';
			else if (tType == "scaling")
				transformationType = 's';
			else if (tType == "rotation")
				transformationType = 'r';

			instance->transformationTypes.push_back(transformationType);
			instance->transformationIds.push_back(transformationId);
		}

		instance->numberOfTransformations = instance->transformationIds.size();
		this->instances.push_back(instance);
	}
}

void Scene::assignColorToPixel(int x, int y, Color c)
{
	image[y][x] = c;
}

/*
	Initializes image with background color
*/
void Scene::initializeImage(Camera *camera)
{
	image.clear();
	depth.clear();

	// Allocate image as image[y][x]
	image.resize(camera->verRes, vector<Color>(camera->horRes, backgroundColor));
	depth.resize(camera->verRes, vector<double>(camera->horRes, 1.01));
}

/*
	If given value is less than 0, converts value to 0.
	If given value is more than 255, converts value to 255.
	Otherwise returns value itself.
*/
int Scene::makeBetweenZeroAnd255(double value)
{
	if (value >= 255.0)
		return 255;
	if (value <= 0.0)
		return 0;
	return (int)(value);
}

/*
	Writes contents of image (vector<vector<Color>>) into a PPM file.
*/
void Scene::writeImageToPPMFile(Camera *camera)
{
	ofstream fout(camera->outputFilename.c_str());

	fout << "P3\n";
	fout << "# " << camera->outputFilename << "\n";
	fout << camera->horRes << " " << camera->verRes << "\n";
	fout << "255\n";

	// Output from top to bottom, y = verRes-1 down to 0
	for (int y = camera->verRes - 1; y >= 0; y--)
	{
		for (int x = 0; x < camera->horRes; x++)
		{
			Color &p = image[y][x];
			fout << makeBetweenZeroAnd255(p.r) << " "
				 << makeBetweenZeroAnd255(p.g) << " "
				 << makeBetweenZeroAnd255(p.b) << " ";
		}
		fout << "\n";
	}
}

/*
	Transformations, clipping, culling, rasterization are done here.
*/
void Scene::forwardRenderingPipeline(Camera *camera)
{
	// Precompute camera-related matrices
	Matrix4 viewportMatrix = getViewportMatrix(camera);
	Matrix4 projectionMatrix = getProjectionMatrix(camera);
	Matrix4 cameraMatrix = getCameraTransformMatrix(camera);

	// For each instance, transform its mesh triangles and rasterize
	for (size_t idx = 0; idx < instances.size(); idx++)
	{
		Instance *current_instance = instances[idx];
		Mesh current_mesh = current_instance->mesh;

		// Model (instance) transformation
		Matrix4 modelMatrix = CreateTransformationMatrix(current_instance);

		for (int t = 0; t < current_mesh.numberOfTriangles; t++)
		{
			Triangle tri = current_mesh.triangles[t];

			// Convert triangle vertices to homogeneous Vec4WithColor (t=1)
			Vec4WithColor v1(tri.v1.x, tri.v1.y, tri.v1.z, 1.0, tri.v1.color);
			Vec4WithColor v2(tri.v2.x, tri.v2.y, tri.v2.z, 1.0, tri.v2.color);
			Vec4WithColor v3(tri.v3.x, tri.v3.y, tri.v3.z, 1.0, tri.v3.color);

			// Model -> Camera space
			v1 = multiplyMatrixWithVec4WithColor(cameraMatrix, multiplyMatrixWithVec4WithColor(modelMatrix, v1));
			v2 = multiplyMatrixWithVec4WithColor(cameraMatrix, multiplyMatrixWithVec4WithColor(modelMatrix, v2));
			v3 = multiplyMatrixWithVec4WithColor(cameraMatrix, multiplyMatrixWithVec4WithColor(modelMatrix, v3));

			// Back-face culling (in camera space)
			if (this->cullingEnabled)
			{
				Vec3 a = subtractVec3(Vec3(v2.x, v2.y, v2.z), Vec3(v1.x, v1.y, v1.z));
				Vec3 b = subtractVec3(Vec3(v3.x, v3.y, v3.z), Vec3(v1.x, v1.y, v1.z));
				Vec3 normal = crossProductVec3(a, b);

				// In camera space Z decreases toward camera (z = -1 is forward).
				// A face is visible if normal.z > 0 (pointing towards camera).
				if (normal.z < 0)
					continue;
			} // Projection
			v1 = multiplyMatrixWithVec4WithColor(projectionMatrix, v1);
			v2 = multiplyMatrixWithVec4WithColor(projectionMatrix, v2);
			v3 = multiplyMatrixWithVec4WithColor(projectionMatrix, v3);

			// Perspective divide (homogeneous normalization)
			if (v1.t != 0.0)
			{
				v1.x /= v1.t;
				v1.y /= v1.t;
				v1.z /= v1.t;
				v1.t = 1.0;
			}
			if (v2.t != 0.0)
			{
				v2.x /= v2.t;
				v2.y /= v2.t;
				v2.z /= v2.t;
				v2.t = 1.0;
			}
			if (v3.t != 0.0)
			{
				v3.x /= v3.t;
				v3.y /= v3.t;
				v3.z /= v3.t;
				v3.t = 1.0;
			}

			// Viewport transform -> screen coordinates
			Vec4WithColor s1 = multiplyMatrixWithVec4WithColor(viewportMatrix, v1);
			Vec4WithColor s2 = multiplyMatrixWithVec4WithColor(viewportMatrix, v2);
			Vec4WithColor s3 = multiplyMatrixWithVec4WithColor(viewportMatrix, v3);

			// Rasterize or draw wireframe depending on instance type
			if (current_instance->instanceType == WIREFRAME_INSTANCE)
			{
				drawLine(s1, s2, this->image, this->depth);
				drawLine(s2, s3, this->image, this->depth);
				drawLine(s3, s1, this->image, this->depth);
			}
			else
			{
				rasterizeTriangle(s1, s2, s3, this->image, this->depth);
			}
		}
	}
}

Matrix4 Scene::CreateTransformationMatrix(Instance *instance)
{
	Matrix4 result = getIdentityMatrix();

	// Apply transformations IN GIVEN ORDER but as LEFT MULTIPLICATIONS
	for (int j = 0; j < instance->numberOfTransformations; j++)
	{
		char type = instance->transformationTypes[j];
		int id = instance->transformationIds[j];

		if (type == 't')
		{
			Translation *tr = translations[id - 1];
			Matrix4 T = getIdentityMatrix();
			T.values[0][3] = tr->tx;
			T.values[1][3] = tr->ty;
			T.values[2][3] = tr->tz;

			result = multiplyMatrixWithMatrix(T, result);
		}
		else if (type == 's')
		{
			Scaling *sc = scalings[id - 1];
			Matrix4 S = getIdentityMatrix();
			S.values[0][0] = sc->sx;
			S.values[1][1] = sc->sy;
			S.values[2][2] = sc->sz;

			result = multiplyMatrixWithMatrix(S, result);
		}
		else if (type == 'r')
		{
			Rotation *rot = rotations[id - 1];
			Matrix4 R = getRotationMatrix(rot->angle, rot->ux, rot->uy, rot->uz);

			result = multiplyMatrixWithMatrix(R, result);
		}
	}

	return result;
}

set<int> finduniqueids(Mesh *current_mesh)
{
	set<int> uniqueVertexIds;
	for (int j = 0; j < current_mesh->numberOfTriangles; j++)
	{
		Triangle tri = current_mesh->triangles[j];
		uniqueVertexIds.insert(tri.v1.vertexId);
		uniqueVertexIds.insert(tri.v2.vertexId);
		uniqueVertexIds.insert(tri.v3.vertexId);
	}

	return uniqueVertexIds;
}